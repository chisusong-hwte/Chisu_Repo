import Foundation
import Darwin
import Combine

/// 로그 경로, 파일 생성, 기록을 한곳에서 관리한다.
/// 화면이나 장비 제어 코드는 파일 입출력 방법을 몰라도 `record`만 호출하면 된다.
final class LogManager: ObservableObject {
    private struct PendingEntry {
        let text: String
        let date: Date
    }

    private static let folderPathKey = "BoxControl_LogFolderPath"
    private static let fileName = "BoxControl.log"
    @Published private(set) var folderPath: String
    private var fileURL: URL?
    private var pendingEntries: [PendingEntry] = []

    init() {
        folderPath = UserDefaults.standard.string(forKey: Self.folderPathKey) ?? ""
    }

    /// 앱 시작 시 이전에 선택했던 폴더를 다시 연결한다.
    /// 프로젝트 이동 등으로 저장된 폴더가 사라졌다면 잘못된 경로를 지우고 새 경로 선택을 기다린다.
    func initializeSavedFolder() throws {
        guard !folderPath.isEmpty else { return }
        let savedFolderURL = URL(fileURLWithPath: folderPath, isDirectory: true).standardizedFileURL
        var isDirectory: ObjCBool = false
        guard FileManager.default.fileExists(atPath: savedFolderURL.path, isDirectory: &isDirectory), isDirectory.boolValue else {
            folderPath = ""
            fileURL = nil
            UserDefaults.standard.removeObject(forKey: Self.folderPathKey)
            return
        }
        try prepare(folderURL: savedFolderURL)
    }

    /// 사용자가 선택한 폴더를 로그 저장 위치로 확정하고 빈 로그 파일도 즉시 준비한다.
    func prepare(folderURL: URL) throws {
        let standardizedFolder = folderURL.standardizedFileURL
        var isDirectory: ObjCBool = false
        guard FileManager.default.fileExists(atPath: standardizedFolder.path, isDirectory: &isDirectory), isDirectory.boolValue else {
            throw LogError.folderDoesNotExist
        }
        let newFileURL = standardizedFolder.appendingPathComponent(Self.fileName)
        if !FileManager.default.fileExists(atPath: newFileURL.path) {
            guard FileManager.default.createFile(atPath: newFileURL.path, contents: nil) else {
                throw LogError.fileCreationFailed
            }
        }
        folderPath = standardizedFolder.path
        fileURL = newFileURL
        UserDefaults.standard.set(folderPath, forKey: Self.folderPathKey)
        flushPendingEntries()
        record("Log Ready : \(newFileURL.path) : User : \(NSUserName())")
    }

    /// 모든 사용자 조작과 장비 응답이 거치는 단일 기록 함수이다.
    /// 로그 파일을 사용자가 삭제했어도 O_CREAT 옵션으로 같은 위치에 자동 재생성한다.
    func record(_ text: String, at date: Date = Date()) {
        guard let fileURL else {
            pendingEntries.append(PendingEntry(text: text, date: date))
            return
        }
        do {
            try LogFileWriter.append(text, to: fileURL, at: date)
        } catch {
            print("[BoxControl] Failed to write Log File: \(error.localizedDescription)")
        }
    }

    private func flushPendingEntries() {
        let entries = pendingEntries
        pendingEntries.removeAll()
        for entry in entries { record(entry.text, at: entry.date) }
    }
}

extension LogManager {
    enum LogError: LocalizedError {
        case folderDoesNotExist
        case fileCreationFailed

        var errorDescription: String? {
            switch self {
            case .folderDoesNotExist: return "Log Folder does not exist."
            case .fileCreationFailed: return "Failed to create Log File."
            }
        }
    }
}

/// 실제 UTF-8 텍스트 파일 쓰기만 담당하는 저수준 도구이다.
/// O_APPEND로 기존 내용을 보존하며, O_CREAT로 삭제된 파일을 다음 기록 시 다시 만든다.
private enum LogFileWriter {
    private static let timestampFormatter: DateFormatter = {
        let formatter = DateFormatter()
        formatter.locale = Locale(identifier: "en_US_POSIX")
        formatter.timeZone = .autoupdatingCurrent
        formatter.dateFormat = "yyyy-MM-dd HH:mm:ss.SSS"
        return formatter
    }()

    static func append(_ text: String, to fileURL: URL, at date: Date) throws {
        // API 응답에 줄바꿈이 있어도 한 동작이 로그 한 줄에 남도록 이스케이프 문자로 바꾼다.
        let singleLine = text.replacingOccurrences(of: "\r", with: "\\r")
            .replacingOccurrences(of: "\n", with: "\\n")
        let line = "\(timestampFormatter.string(from: date)) : \(singleLine)\n"
        let descriptor = fileURL.withUnsafeFileSystemRepresentation { path -> Int32 in
            guard let path else { return -1 }
            return Darwin.open(path, O_WRONLY | O_CREAT | O_APPEND, mode_t(0o644))
        }
        guard descriptor >= 0 else { throw POSIXError(POSIXErrorCode(rawValue: errno) ?? .EIO) }
        let handle = FileHandle(fileDescriptor: descriptor, closeOnDealloc: true)
        defer { try? handle.close() }
        try handle.write(contentsOf: Data(line.utf8))
    }
}
