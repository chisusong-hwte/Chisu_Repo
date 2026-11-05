/*
실제 동작 핵심 구현파일입니다.

[역할]
1. serial port 열기/닫기
2.baud rate 설정
3. command 전송
4. response 읽기
5. BOX 명령어 문자열 생성
6. 응답 파싱
7. 속도 설정, 이동, 센서 읽기 같은 실제 동작 처리

-> 실제 장비와 serial을 총해 명령어를 송수신하는 핵심 기능이 구현되어 있습니다.
*/

#include "BoxCore.h"
#include "SerialCommand.h"

#include <cerrno>
#include <cctype>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <sstream>
#include <string>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

namespace {

//사용자가 timeout 0 이하로 설정한다면, 기본 timeout을 사용하도록 합니다.
constexpr int kDefaultTimeoutMs = 3000;
// BOX 응답에 종료문자가 없으므로 마지막 바이트 이후 이 시간 동안 데이터가
// 추가로 오지 않으면 하나의 응답이 끝난 것으로 판단합니다.
constexpr int kResponseIdleTimeoutMs = 50;
//응답을 읽을 때, 최대 4KB까지 읽도록 제한합니다. (응답이 길어지면, 버퍼 오버플로우 방지)
constexpr size_t kMaxResponseBytes = 4096;

//에러를 초기화합니다.
void clearError(BoxCoreError *error) {
    if (error == nullptr) {
        return;
    }

    error->code = BoxCoreErrorNone;
    error->message[0] = '\0';
}

//에러를 설정합니다.
//에러코드와 메시지를 설정하고, 함수는 항상 0을 반환합니다.
// 함수 반한 규칙: 0 = 실패, 1 = 성공
int fail(BoxCoreError *error, BoxCoreErrorCode code, const std::string &message) {
    if (error != nullptr) {
        error->code = code;
        std::snprintf(error->message, sizeof(error->message), "%s", message.c_str());
    }
    return 0;
}

//posix 에러 메시지를 생성합니다.
//errno를 기반으로 에러 메시지를 생성하며, prefix를 붙여서 반환합니다.
std::string posixMessage(const char *prefix) {
    std::string message = prefix == nullptr ? "POSIX error." : prefix;
    message += " ";
    message += std::strerror(errno);
    return message;
}

//사용자가 입력하는 숫자 baud rate를 posix speed_t 값으로 변환합니다.
//posix cfsetispeed/cfsetospeed 함수는 speed_t 타입을 사용하며, b9600같은 speed_t 상수를 요구합니다.
//지원하지 않는 값이면 false를 반환합니다.
bool baudToSpeed(long baudRate, speed_t *speed) {
    if (speed == nullptr) {
        return false;
    }

    switch (baudRate) {
        case 0: *speed = B0; return true;
        case 50: *speed = B50; return true;
        case 75: *speed = B75; return true;
        case 110: *speed = B110; return true;
        case 134: *speed = B134; return true;
        case 150: *speed = B150; return true;
        case 200: *speed = B200; return true;
        case 300: *speed = B300; return true;
        case 600: *speed = B600; return true;
        case 1200: *speed = B1200; return true;
        case 1800: *speed = B1800; return true;
        case 2400: *speed = B2400; return true;
        case 4800: *speed = B4800; return true;
        case 9600: *speed = B9600; return true;
        case 14400: *speed = B14400; return true;
        case 19200: *speed = B19200; return true;
        case 38400: *speed = B38400; return true;
        case 57600: *speed = B57600; return true;
        case 115200: *speed = B115200; return true;
        case 230400: *speed = B230400; return true;
        default: return false;
    }
}

//문자열 앞뒤 공백,탭,CR,LF를 제거합니다.
std::string trim(const std::string &value) {
    const char *spaces = " \t\r\n";
    size_t start = value.find_first_not_of(spaces);
    if (start == std::string::npos) {
        return "";
    }

    size_t end = value.find_last_not_of(spaces);
    return value.substr(start, end - start + 1);
}

//영문 소문자만 대문자로 변환합니다. (영문자 외의 문자는 그대로 둡니다.)
std::string uppercased(std::string value) {
    for (char &ch : value) {
        if (ch >= 'a' && ch <= 'z') {
            ch = static_cast<char>(ch - 'a' + 'A');
        }
    }
    return value;
}

// 응답 전체를 char* 버퍼로 복사합니다. 버퍼가 부족하면 실패합니다.
bool copyResponse(const std::string &response, char *buffer, size_t bufferSize) {
    if (buffer == nullptr || bufferSize == 0) {
        return false;
    }
    if (response.size() >= bufferSize) {
        buffer[0] = '\0';
        return false;
    }
    std::snprintf(buffer, bufferSize, "%s", response.c_str());
    return true;
}

bool isBoxOkResponse(const std::string &response) {
    const std::string normalized = uppercased(trim(response));
    return normalized == "OK" ||
        (normalized.size() > 2 && normalized.compare(normalized.size() - 2, 2, "OK") == 0);
}

// BOX 오류 응답은 공백을 제외한 전체 문자열이 "ERR" + 숫자 형식이어야 합니다.
// 예: ERR10, ERR100은 오류이고 ERR:10, ABCERR10, ERR10X는 정의되지 않은 응답입니다.
bool parseBoxErrorResponse(const std::string &response, long *boxErrorCode) {
    std::string normalized = uppercased(trim(response));
    if (normalized.size() <= 3 || normalized.compare(0, 3, "ERR") != 0) {
        return false;
    }

    for (size_t i = 3; i < normalized.size(); ++i) {
        if (normalized[i] < '0' || normalized[i] > '9') {
            return false;
        }
    }

    char *end = nullptr;
    errno = 0;
    long parsed = std::strtol(normalized.c_str() + 3, &end, 10);
    if (errno != 0 || end == normalized.c_str() + 3 || *end != '\0') {
        return false;
    }

    if (boxErrorCode != nullptr) {
        *boxErrorCode = parsed;
    }
    return true;
}

int failBoxResponse(BoxCoreError *error, const std::string &response) {
    // BOX가 보낸 ERR 응답을 공개 API의 실패 반환값과 LastError에 그대로 전달합니다.
    return fail(error, BoxCoreErrorOperationFailed, trim(response));
}

// 헤더를 변경하지 않고 기존 InvalidResponse를 정의되지 않은 응답으로 사용합니다.
int failUndefinedResponse(BoxCoreError *error, const char *command, const std::string &response) {
    // BOX 응답이 있으면 가공하지 않고 그대로 공개 API 반환값과 LastError에 전달합니다.
    (void)command;
    return fail(error, BoxCoreErrorInvalidResponse, trim(response));
}

// 응답의 마지막 필드를 ':' 기준으로 추출하던 함수입니다.
// ERR 뒤 숫자를 정상 조회값으로 오인할 수 있어 현재는 사용하지 않습니다.
// std::string lastField(const std::string &response) {
//     size_t separator = response.find_last_of(':');
//     if (separator == std::string::npos || separator + 1 >= response.size()) {
//         return trim(response);
//     }
//
//     return trim(response.substr(separator + 1));
// }

// 응답 전체가 정수일 때만 성공합니다. ERR10 같은 문자열은 실패합니다.
bool parseLong(const std::string &text, long *value) {
    if (value == nullptr) {
        return false;
    }

    char *end = nullptr;
    errno = 0;
    long parsed = std::strtol(text.c_str(), &end, 10);
    if (errno != 0 || end == text.c_str()) {
        return false;
    }

    while (*end != '\0' && std::isspace(static_cast<unsigned char>(*end))) {
        ++end;
    }
    if (*end != '\0') {
        return false;
    }

    *value = parsed;
    return true;
}

// 문자열 중간의 숫자를 찾는 방식은 오류 코드의 숫자를 정상값으로 오인하므로 사용하지 않습니다.

//실수값을 파싱합니다, 
bool parseDouble(const std::string &text, double *value) {
    if (value == nullptr) {
        return false;
    }

    char *end = nullptr;
    errno = 0;
    double parsed = std::strtod(text.c_str(), &end);
    if (errno != 0 || end == text.c_str()) {
        return false;
    }

    while (*end != '\0' && std::isspace(static_cast<unsigned char>(*end))) {
        ++end;
    }
    if (*end != '\0') {
        return false;
    }

    *value = parsed;
    return true;
}

// 캘리브레이션 응답 전체가 쉼표로 구분된 숫자 3개 형식일 때만 성공합니다.
bool parseThreeDoubles(const std::string &text, double *value1, double *value2, double *value3) {
    double values[3] = {0.0, 0.0, 0.0};
    int consumed = -1;
    int count = std::sscanf(text.c_str(), " ( %lf , %lf , %lf ) %n",
        &values[0], &values[1], &values[2], &consumed);

    if (count != 3 || consumed < 0 || text[static_cast<size_t>(consumed)] != '\0') {
        consumed = -1;
        count = std::sscanf(text.c_str(), " %lf , %lf , %lf %n",
            &values[0], &values[1], &values[2], &consumed);
    }

    if (count != 3 || consumed < 0 || text[static_cast<size_t>(consumed)] != '\0') {
        return false;
    }

    if (value1 != nullptr) *value1 = values[0];
    if (value2 != nullptr) *value2 = values[1];
    if (value3 != nullptr) *value3 = values[2];
    return true;
}

// 좌표 응답 전체가 숫자 4개 형식일 때만 성공합니다.
bool parseFourDoubles(const std::string &text, double *x, double *y, double *z, double *u) {
    double values[4] = {0.0, 0.0, 0.0, 0.0};
    int consumed = -1;
    int count = std::sscanf(text.c_str(), " ( %lf , %lf , %lf , %lf ) %n",
        &values[0], &values[1], &values[2], &values[3], &consumed);

    if (count != 4 || consumed < 0 || text[static_cast<size_t>(consumed)] != '\0') {
        consumed = -1;
        count = std::sscanf(text.c_str(), " %lf , %lf , %lf , %lf %n",
            &values[0], &values[1], &values[2], &values[3], &consumed);
    }

    if (count != 4 || consumed < 0 || text[static_cast<size_t>(consumed)] != '\0') {
        return false;
    }

    if (x != nullptr) {
        *x = values[0];
    }
    if (y != nullptr) {
        *y = values[1];
    }
    if (z != nullptr) {
        *z = values[2];
    }
    if (u != nullptr) {
        *u = values[3];
    }
    return true;
}

int motorNumber(const char *axis) {
    if (axis == nullptr || std::strncmp(axis, "MOTOR", 5) != 0 ||
        axis[5] < '1' || axis[5] > '4' || axis[6] != '\0') {
        return 0;
    }
    return axis[5] - '0';
}


/*
실제 posix serial port를 열고, 설정하고, 명령어를 송수신하는 클래스입니다.
fileDescriptor_ 는 운영체제가 반환한 시리얼 포트 핸들을 저장합니다.
timeoutMs_ 는 사용자가 설정한 timeout을 저장하며, 0 이하이면 기본 timeout을 사용합니다.
port_ 는 사용자가 설정한 serial port 경로를 저장합니다.
boadRate_ 는 사용자가 설정한 baud rate를 저장합니다.

*/
class SerialPort {
public:

//serial post 객체가 제거될 때 자동으로 시리얼 포트를 닫습니다.
    ~SerialPort() {
        closePort();
    }

    //serial port를 엽니다. (path, baudRate, timeoutMs) 
    // 순서
    // 기존에러 초기화 -> path, baudRate 유효성 검사 -> 기존 포트 닫기 -> open() -> configureDescriptor() -> 성공시 1 반환, 실패시 0 반환
    int openPort(const char *path, long baudRate, long timeoutMs, BoxCoreError *error) {
        clearError(error);

        if (path == nullptr || path[0] == '\0') {
            return fail(error, BoxCoreErrorInvalidPort, "Serial port path is empty.");
        }

        if (baudRate <= 0) {
            return fail(error, BoxCoreErrorInvalidBaudRate, "Baud rate must be greater than zero.");
        }

        speed_t speed = 0;
        if (!baudToSpeed(baudRate, &speed)) {
            return fail(error, BoxCoreErrorInvalidBaudRate, "Unsupported baud rate.");
        }

        closePort();

        // O_RDWR: 읽기쓰기 모두 사용, O_NOCTTY: 다른 프로세스가 이 포트를 제어하지 못하도록 함, O_NONBLOCK: 블로킹 모드가 아닌 논블로킹 모드로 열기
        int descriptor = ::open(path, O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (descriptor == -1) {
            return fail(error, BoxCoreErrorOperationFailed, posixMessage("Unable to open the serial port."));
        }

        if (!configureDescriptor(descriptor, speed, error)) {
            ::close(descriptor);
            return 0;
        }

        fileDescriptor_ = descriptor;
        port_ = path;
        baudRate_ = baudRate;
        timeoutMs_ = timeoutMs > 0 ? static_cast<int>(timeoutMs) : kDefaultTimeoutMs;
        return 1;
    }

    void closePort() {
        if (fileDescriptor_ == -1) {
            return;
        }

        int descriptor = fileDescriptor_;
        fileDescriptor_ = -1;
        // 종료 시 장치의 송신 완료를 기다리지 않고 즉시 파일 디스크립터를 닫습니다.
        // USB Serial 장치 상태에 따라 tcdrain()이 무기한 대기할 수 있습니다.
        ::close(descriptor);
    }

    // 연결확인 -> 연결되어 있으면 true, 아니면 false 반환
    // 명령 종결문자 정규화 -> 기존 CR/LF를 제거하고 CR('\r') 하나만 붙여서 전송
    ////deadline 계산 -> 현재시간 + timeoutMs_를 계산하여 deadline을 설정
    // writeAll() 호출 -> 명령어를 전송, 실패시 에러 설정
    // readLine() 호출 -> 응답을 읽음, 실패시 에러 설정
    // 성공시 1 반환, 실패시 0 반환
    //
    int sendCommand(const std::string &command, std::string *response, BoxCoreError *error, long timeoutOverrideMs = 0) {
        // 한 명령의 전송/응답 처리가 끝날 때까지 다음 명령 진입을 막습니다.
        std::lock_guard<std::mutex> lock(commandMutex_);

        // 명령을 보내기 직전에 Serial 포트가 열려 있고 유효한지 다시 확인합니다.
        if (!hasValidConnection()) {
            invalidateConnection();
            return fail(error, BoxCoreErrorNotConnected, "Serial port is not connected.");
        }

        // 이전 명령이 timeout된 뒤 늦게 도착한 응답이 다음 명령과 섞이지 않도록
        // 새 명령을 전송하기 직전에 Serial 수신 버퍼만 비웁니다.
        // 송신 버퍼는 유지하므로 아직 전송 중인 현재 명령에는 영향을 주지 않습니다.
        if (::tcflush(fileDescriptor_, TCIFLUSH) == -1) {
            return failSerialIo(error, "Unable to clear the serial receive buffer.");
        }

        std::string commandLine = command;
        while (!commandLine.empty() &&
               (commandLine[commandLine.size() - 1] == '\r' || commandLine[commandLine.size() - 1] == '\n')) {
            commandLine.erase(commandLine.size() - 1);
        }
        commandLine += '\r';

        long commandTimeoutMs = timeoutOverrideMs > 0 ? timeoutOverrideMs : timeoutMs_;
        auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(commandTimeoutMs);
        if (!writeAll(commandLine.data(), commandLine.size(), deadline, error)) {
            return 0;
        }

        if (!readLine(response, deadline, error)) {
            return 0;
        }

        return 1;
    }

private:

    // 파일 디스크립터와 termios 상태를 함께 검사합니다.
    // USB Serial 장치가 제거된 경우 fcntl 또는 tcgetattr이 실패할 수 있습니다.
    bool hasValidConnection() const {
        if (fileDescriptor_ == -1) {
            return false;
        }

        if (::fcntl(fileDescriptor_, F_GETFD) == -1) {
            return false;
        }

        struct termios settings;
        return ::tcgetattr(fileDescriptor_, &settings) != -1;
    }

    // 단선된 포트를 내부적으로 연결 해제 상태로 변경합니다.
    // tcdrain은 호출하지 않아 손상된 장치에서 추가 대기가 발생하지 않게 합니다.
    void invalidateConnection() {
        if (fileDescriptor_ == -1) {
            return;
        }

        int descriptor = fileDescriptor_;
        fileDescriptor_ = -1;
        ::close(descriptor);
    }

    bool isDisconnectError(int errorNumber) const {
        return errorNumber == EBADF || errorNumber == EIO ||
               errorNumber == ENXIO || errorNumber == ENODEV;
    }

    bool failSerialIo(BoxCoreError *error, const char *message) {
        int errorNumber = errno;
        BoxCoreErrorCode code = BoxCoreErrorOperationFailed;
        if (isDisconnectError(errorNumber)) {
            invalidateConnection();
            code = BoxCoreErrorNotConnected;
        }

        errno = errorNumber;
        fail(error, code, posixMessage(message));
        return false;
    }

    //시리얼 설정 -> raw 모드, 8N1, XON/XOFF 비활성화, RTS/CTS 비활성화, baud rate 설정, 버퍼 초기화
    bool configureDescriptor(int descriptor, speed_t speed, BoxCoreError *error) {
        struct termios settings;
        if (::tcgetattr(descriptor, &settings) == -1) {
            fail(error, BoxCoreErrorOperationFailed, posixMessage("Unable to read serial settings."));
            return false;
        }

        ::cfmakeraw(&settings);
        settings.c_cflag |= (CLOCAL | CREAD);
        settings.c_cflag &= ~PARENB;
        settings.c_cflag &= ~CSTOPB;
        settings.c_cflag &= ~CSIZE;
        settings.c_cflag |= CS8;
#ifdef CRTSCTS
        settings.c_cflag &= ~CRTSCTS;
#endif
        settings.c_iflag &= ~(IXON | IXOFF | IXANY);
        settings.c_cc[VMIN] = 0;
        settings.c_cc[VTIME] = 0;

        if (::cfsetispeed(&settings, speed) == -1 || ::cfsetospeed(&settings, speed) == -1) {
            fail(error, BoxCoreErrorOperationFailed, posixMessage("Unable to configure the baud rate."));
            return false;
        }

        if (::tcsetattr(descriptor, TCSANOW, &settings) == -1) {
            fail(error, BoxCoreErrorOperationFailed, posixMessage("Unable to apply serial settings."));
            return false;
        }

        if (::tcflush(descriptor, TCIOFLUSH) == -1) {
            fail(error, BoxCoreErrorOperationFailed, posixMessage("Unable to clear the serial buffers."));
            return false;
        }

        return true;
    }

    bool waitForDescriptor(bool writable, std::chrono::steady_clock::time_point deadline, BoxCoreError *error) {
        while (true) {
            auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                fail(error, BoxCoreErrorInvalidResponse, writable ? "Timed out waiting to write to the serial port." : "Timed out waiting for a serial response.");
                return false;
            }

            auto remaining = std::chrono::duration_cast<std::chrono::microseconds>(deadline - now);
            struct timeval timeout;
            timeout.tv_sec = static_cast<long>(remaining.count() / 1000000);
            timeout.tv_usec = static_cast<int>(remaining.count() % 1000000);

            fd_set readSet;
            fd_set writeSet;
            FD_ZERO(&readSet);
            FD_ZERO(&writeSet);

            if (writable) {
                FD_SET(fileDescriptor_, &writeSet);
            } else {
                FD_SET(fileDescriptor_, &readSet);
            }

            int result = ::select(fileDescriptor_ + 1, writable ? nullptr : &readSet, writable ? &writeSet : nullptr, nullptr, &timeout);
            if (result > 0) {
                return true;
            }

            if (result == 0) {
                fail(error, BoxCoreErrorInvalidResponse, writable ? "Timed out waiting to write to the serial port." : "Timed out waiting for a serial response.");
                return false;
            }

            if (errno == EINTR) {
                continue;
            }

            return failSerialIo(error, writable ? "Failed while waiting to write to the serial port." : "Failed while waiting to read from the serial port.");
        }
    }

    // serial 포트에 데이터를 모두 씁니다. (write()는 한 번에 모든 데이터를 쓰지 못할 수 있으므로 반복해서 씁니다.)
    // deadline까지 쓰기 완료되지 않으면 실패로 처리합니다.
    bool writeAll(const char *bytes, size_t length, std::chrono::steady_clock::time_point deadline, BoxCoreError *error) {
        size_t bytesWritten = 0;
        while (bytesWritten < length) {
            if (!waitForDescriptor(true, deadline, error)) {
                return false;
            }

            ssize_t result = ::write(fileDescriptor_, bytes + bytesWritten, length - bytesWritten);
            if (result > 0) {
                bytesWritten += static_cast<size_t>(result);
                continue;
            }

            if (result == -1 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) {
                continue;
            }

            return failSerialIo(error, "Unable to write to the serial port.");
        }

        return true;
    }

    // BOX 응답을 읽습니다.
    // '\n'을 받으면 즉시 완료하고, 종료문자가 없는 응답은 마지막 바이트 수신 후
    // kResponseIdleTimeoutMs 동안 추가 데이터가 없을 때 완료된 것으로 판단합니다.
    // 첫 바이트조차 오지 않으면 사용자가 지정한 전체 timeout까지 기다린 뒤 실패합니다.
    bool readLine(std::string *response, std::chrono::steady_clock::time_point deadline, BoxCoreError *error) {
        std::string buffer;
        buffer.reserve(256);
        std::chrono::steady_clock::time_point lastByteTime;

        while (buffer.size() < kMaxResponseBytes) {
            std::chrono::steady_clock::time_point readDeadline = deadline;
            if (!buffer.empty()) {
                std::chrono::steady_clock::time_point idleDeadline =
                    lastByteTime + std::chrono::milliseconds(kResponseIdleTimeoutMs);
                if (idleDeadline < readDeadline) {
                    readDeadline = idleDeadline;
                }
            }

            if (!waitForDescriptor(false, readDeadline, error)) {
                if (!buffer.empty()) {
                    std::chrono::steady_clock::time_point idleDeadline =
                        lastByteTime + std::chrono::milliseconds(kResponseIdleTimeoutMs);

                    // 전체 timeout이 아니라 바이트 간 idle 시간이 지난 경우에는
                    // 종료문자가 없는 BOX 응답이 정상적으로 끝난 것으로 처리합니다.
                    if (idleDeadline < deadline && std::chrono::steady_clock::now() >= idleDeadline) {
                        std::string trimmed = trim(buffer);
                        if (trimmed.empty()) {
                            return fail(error, BoxCoreErrorInvalidResponse, "Serial response is empty.");
                        }
                        if (response != nullptr) {
                            *response = trimmed;
                        }
                        clearError(error);
                        return true;
                    }

                    return fail(error, BoxCoreErrorInvalidResponse,
                        "Timed out while receiving the BOX response. Received data: " + trim(buffer));
                }
                return false;
            }

            char byte = '\0';
            ssize_t result = ::read(fileDescriptor_, &byte, 1);
            if (result > 0) {
                lastByteTime = std::chrono::steady_clock::now();
                if (byte == '\n') {
                    break;
                }
                if (byte != '\r') {
                    buffer.push_back(byte);
                }
                continue;
            }

            if (result == 0) {
                continue;
            }

            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }

            return failSerialIo(error, "Unable to read from the serial port.");
        }

        if (buffer.size() >= kMaxResponseBytes) {
            return fail(error, BoxCoreErrorInvalidResponse, "Serial response exceeds the maximum length.");
        }

        std::string trimmed = trim(buffer);
        if (trimmed.empty()) {
            return fail(error, BoxCoreErrorInvalidResponse, "Serial response is empty.");
        }

        if (response != nullptr) {
            *response = trimmed;
        }

        clearError(error);
        return true;
    }

    int fileDescriptor_ = -1;
    int timeoutMs_ = kDefaultTimeoutMs;
    long baudRate_ = 0;
    std::string port_;
    std::mutex commandMutex_;
};

} // namespace


//core하나당 serial포트 하나를 관리합니다.
//BoxCore 객체는 SerialPort 객체를 소유하며, 시리얼 포트와의 통신을 담당합니다.
struct BoxCore {
    SerialPort serial;
};

//
BoxCore *BoxCoreCreate(void) {
    return new BoxCore();
}

void BoxCoreDestroy(BoxCore *core) {
    delete core;
}


const char *BoxCoreGetVersion(void) {
    return "0.1.0";
}

//core가 null인지 확인 후 serial.openPort() 호출 -> 성공시 1 반환, 실패시 0 반환
int BoxCoreConnect(BoxCore *core, const char *serialPort, long baudRate, long timeoutMs, BoxCoreError *error) {
    if (core == nullptr) {
        return fail(error, BoxCoreErrorOperationFailed, "Core object is null.");
    }

    return core->serial.openPort(serialPort, baudRate, timeoutMs, error);
}

void BoxCoreDisconnect(BoxCore *core) {
    if (core != nullptr) {
        core->serial.closePort();
    }
}

//모든 장비 명령 함수가 최종적으로 거쳐가는 공통 함수
//명령 유효성 검사 -> serial.sendCommand() 호출 -> 응답 파싱 -> 성공시 1 반환, 실패시 0 반환
//기본적으로 모든 명령이 응답을 반환한다는것을 가정합니다. 
int BoxCoreSendRawCommand(BoxCore *core, const char *command, char *response, size_t responseSize, BoxCoreError *error) {
    if (core == nullptr) {
        return fail(error, BoxCoreErrorOperationFailed, "Core object is null.");
    }

    if (command == nullptr || command[0] == '\0') {
        return fail(error, BoxCoreErrorUnsupportedCommand, "Command string is empty.");
    }

    std::string value;
    int result = core->serial.sendCommand(command, &value, error);
    if (!result) {
        return 0;
    }

    // 조회/동작 명령 모두 파싱 전에 ERR + 숫자 형식인지 먼저 검사합니다.
    // 추출한 숫자는 BOX 에러 목록을 받으면 영어 메시지와 매핑할 예정입니다.
    long boxErrorCode = 0;
    if (parseBoxErrorResponse(value, &boxErrorCode)) {
        (void)boxErrorCode;
        return failBoxResponse(error, value);
    }

    // 출력 버퍼가 없는 설정/동작 명령은 정확히 OK일 때만 성공입니다.
    if (response == nullptr || responseSize == 0) {
        if (!isBoxOkResponse(value)) {
            return failUndefinedResponse(error, command, value);
        }
        clearError(error);
        return 1;
    }

    // 조회 명령은 응답 전체를 각 명령의 엄격한 파서로 전달합니다.
    if (!copyResponse(value, response, responseSize)) {
        return fail(error, BoxCoreErrorInvalidResponse, trim(value));
    }
    clearError(error);
    return 1;
}

int BoxCoreSetSpeed(BoxCore *core, const char *axis, long speed, BoxCoreError *error) {
    std::string command = SerialCommand::SetMotorSpeed(motorNumber(axis), speed);
    return BoxCoreSendRawCommand(core, command.c_str(), nullptr, 0, error);
}

int BoxCoreQuerySpeed(BoxCore *core, const char *axis, long *speed, BoxCoreError *error) {
    std::string command = SerialCommand::ReadMotorSpeed(motorNumber(axis));

    char response[256] = {0};
    if (!BoxCoreSendRawCommand(core, command.c_str(), response, sizeof(response), error)) {
        return 0;
    }

    long parsed = 0;
    if (!parseLong(response, &parsed)) {
        return failUndefinedResponse(error, command.c_str(), response);
    }

    if (speed != nullptr) {
        *speed = parsed;
    }
    return 1;
}

int BoxCoreMoveAxis(BoxCore *core, const char *axis, double position, BoxCoreError *error) {
    std::string command = SerialCommand::MoveMotor(motorNumber(axis), position);
    return BoxCoreSendRawCommand(core, command.c_str(), nullptr, 0, error);
}

int BoxCoreGoHome(BoxCore *core, long timeoutMs, BoxCoreError *error) {
    if (core == nullptr) {
        return fail(error, BoxCoreErrorOperationFailed, "Core object is null.");
    }

    std::string response;
    const std::string command = SerialCommand::Homing();
    if (!core->serial.sendCommand(command, &response, error, timeoutMs)) {
        return 0;
    }
    long boxErrorCode = 0;
    if (parseBoxErrorResponse(response, &boxErrorCode)) {
        (void)boxErrorCode;
        return failBoxResponse(error, response);
    }
    if (!isBoxOkResponse(response)) {
        return failUndefinedResponse(error, command.c_str(), response);
    }
    clearError(error);
    return 1;
}

int BoxCoreReset(BoxCore *core, long timeoutMs, BoxCoreError *error) {
    if (core == nullptr) {
        return fail(error, BoxCoreErrorOperationFailed, "Core object is null.");
    }

    std::string response;
    const std::string command = SerialCommand::Reset();
    if (!core->serial.sendCommand(command, &response, error, timeoutMs)) {
        return 0;
    }
    long boxErrorCode = 0;
    if (parseBoxErrorResponse(response, &boxErrorCode)) {
        (void)boxErrorCode;
        return failBoxResponse(error, response);
    }
    if (!isBoxOkResponse(response)) {
        return failUndefinedResponse(error, command.c_str(), response);
    }
    clearError(error);
    return 1;
}

int BoxCoreGetAngle(BoxCore *core, double *angle, BoxCoreError *error) {
    const std::string command = SerialCommand::ReadLaser();
    char response[256] = {0};
    if (!BoxCoreSendRawCommand(core, command.c_str(), response, sizeof(response), error)) {
        return 0;
    }

    double parsed = 0.0;
    if (!parseDouble(response, &parsed)) {
        return failUndefinedResponse(error, command.c_str(), response);
    }

    if (angle != nullptr) {
        *angle = parsed;
    }
    return 1;
}

int BoxCoreSetZeroDegree(BoxCore *core, int relative, BoxCoreError *error) {
    (void)relative;
    return BoxCoreSendRawCommand(core, SerialCommand::SaveCalibrationPosition().c_str(), nullptr, 0, error);
}

int BoxCoreOpenBox(BoxCore *core, BoxCoreError *error) {
    return BoxCoreSendRawCommand(core, SerialCommand::OpenDoor().c_str(), nullptr, 0, error);
}

int BoxCoreCloseBox(BoxCore *core, BoxCoreError *error) {
    return BoxCoreSendRawCommand(core, SerialCommand::CloseDoor().c_str(), nullptr, 0, error);
}

int BoxCoreGetDoorStatus(BoxCore *core, BoxCoreDoorStatus *status, BoxCoreError *error) {
    const std::string command = SerialCommand::ReadStatus();
    char response[256] = {0};
    if (!BoxCoreSendRawCommand(core, command.c_str(), response, sizeof(response), error)) {
        return 0;
    }

    std::string normalized = uppercased(trim(response));
    BoxCoreDoorStatus parsed = BoxCoreDoorUnknown;
    if (normalized == "OPEN" || normalized == "OPEND" || normalized == "OPENED") {
        parsed = BoxCoreDoorOpen;
    } else if (normalized == "CLOSE" || normalized == "CLOSED") {
        parsed = BoxCoreDoorClosed;
    } else if (normalized == "INIT") {
        parsed = BoxCoreDoorUnknown;
    } else {
        return failUndefinedResponse(error, command.c_str(), response);
    }

    if (status != nullptr) {
        *status = parsed;
    }
    return 1;
}

int BoxCoreGetSensorStatus(BoxCore *core, const char *sensor, int *status, BoxCoreError *error) {
    char response[256] = {0};
    if (!BoxCoreSendRawCommand(core, sensor, response, sizeof(response), error)) {
        return 0;
    }

    std::string normalized = uppercased(response);
    int parsed = -1;
    if (normalized.find(":1") != std::string::npos || normalized.find("HIGH") != std::string::npos) {
        parsed = 1;
    } else if (normalized.find(":0") != std::string::npos || normalized.find("LOW") != std::string::npos) {
        parsed = 0;
    } else {
        return failUndefinedResponse(error, sensor, response);
    }

    if (status != nullptr) {
        *status = parsed;
    }
    return 1;
}

int BoxCoreCylinderAction(BoxCore *core, const char *direction, BoxCoreError *error) {
    return BoxCoreSendRawCommand(core, direction, nullptr, 0, error);
}

int BoxCoreLaserCalibration(BoxCore *core, const char *command, BoxCoreError *error) {
    if (command == nullptr || command[0] == '\0') {
        return fail(error, BoxCoreErrorUnsupportedCommand, "Calibration command is empty.");
    }
    // CAL 명령은 BOX의 동작 완료 응답인 OK를 받아야 성공합니다.
    return BoxCoreSendRawCommand(core, command, nullptr, 0, error);
}

int BoxCoreCalResult(BoxCore *core,
    double *calibrationValue1, double *calibrationValue2, double *calibrationValue3, BoxCoreError *error) {
    const std::string command = SerialCommand::CalibrationResult();
    char response[256] = {0};
    if (!BoxCoreSendRawCommand(core, command.c_str(), response, sizeof(response), error)) {
        return 0;
    }

    double parsed1 = 0.0;
    double parsed2 = 0.0;
    double parsed3 = 0.0;
    if (parseThreeDoubles(response, &parsed1, &parsed2, &parsed3)) {
        if (calibrationValue1 != nullptr) *calibrationValue1 = parsed1;
        if (calibrationValue2 != nullptr) *calibrationValue2 = parsed2;
        if (calibrationValue3 != nullptr) *calibrationValue3 = parsed3;
        clearError(error);
        return 1;
    }
    return failUndefinedResponse(error, command.c_str(), response);
}

int BoxCoreMoveAll(BoxCore *core, BoxCorePoint point, BoxCoreError *error) {
    std::string command = SerialCommand::MoveAll(point.x, point.y, point.z, point.u);
    return BoxCoreSendRawCommand(core, command.c_str(), nullptr, 0, error);
}

int BoxCoreSavePosition(BoxCore *core, BoxCoreError *error) {
    return BoxCoreSendRawCommand(core, SerialCommand::SaveCalibrationPosition().c_str(), nullptr, 0, error);
}

int BoxCoreGetPosition(BoxCore *core, BoxCorePoint *point, BoxCoreError *error) {
    const std::string command = SerialCommand::ReadAllPositions();
    char response[256] = {0};
    if (!BoxCoreSendRawCommand(core, command.c_str(), response, sizeof(response), error)) {
        return 0;
    }

    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double u = 0.0;
    if (!parseFourDoubles(response, &x, &y, &z, &u)) {
        return failUndefinedResponse(error, command.c_str(), response);
    }

    if (point != nullptr) {
        point->x = x;
        point->y = y;
        point->z = z;
        point->u = u;
    }
    return 1;
}

int BoxCoreUnsupported(const char *functionName, BoxCoreError *error) {
    std::string name = functionName == nullptr ? "Requested" : functionName;
    return fail(error, BoxCoreErrorUnsupportedCommand, name + " is not supported by the current dylib.");
}
