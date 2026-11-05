import Foundation
import SwiftUI
import Combine

/// BOX Control 탭의 상태와 장비 명령을 관리한다.
/// 화면은 값을 보여주고 버튼 이벤트만 전달하며, 실제 검증과 API 호출은 모두 이 클래스에서 처리한다.
final class BoxControlTabViewModel: ObservableObject {
    @Published var serialPaths: [String] = []
    @Published var selectedSerialPath = ""
    @Published var selectedRate = 9600
    @Published var timeoutText = "15000"
    @Published private(set) var isConnected = false
    @Published private(set) var isRunning = false
    @Published var showAlert = false
    @Published var alertText = ""
    @Published var relativeX = "1"
    @Published var relativeY = "1"
    @Published var relativeZ = "1"
    @Published var relativeU = "1"
    @Published var absoluteX = ""
    @Published var absoluteY = ""
    @Published var absoluteZ = ""
    @Published var absoluteU = ""
    @Published var speedX = ""
    @Published var speedY = ""
    @Published var speedZ = ""
    @Published var speedU = ""
    @Published private(set) var doorOpenStatus = "-"
    @Published private(set) var doorCloseStatus = "-"
    @Published private(set) var doorReadStatus = "-"
    @Published private(set) var cylinderInStatus = "-"
    @Published private(set) var cylinderOutStatus = "-"
    @Published private(set) var cylinderReadStatus = "-"
    @Published private(set) var homeStatus = "-"
    @Published private(set) var resetStatus = "-"
    @Published private(set) var responseText = "Box response: -"

    let rates = [9600, 19200, 38400, 57600, 115200]
    let logManager: LogManager
    private let libraryPath = "dist/libBoxControlLibrary.dylib"
    private var api: BoxControlLibraryC?
    private var didStart = false

    init(logManager: LogManager) {
        self.logManager = logManager
    }

    /// SwiftUI 화면이 다시 나타나더라도 시작 로그와 포트 검색은 한 번만 실행한다.
    func startApplication() {
        guard !didStart else { return }
        didStart = true
        do {
            try logManager.initializeSavedFolder()
        } catch {
            showMessage(error.localizedDescription)
        }
        logManager.record("App Started : User : \(NSUserName()) : PID : \(ProcessInfo.processInfo.processIdentifier)")
        refreshPorts()
    }

    // MARK: - 시리얼 연결

    func refreshPorts() {
        do {
            let ports = try FileManager.default.contentsOfDirectory(atPath: "/dev")
                .filter {
                    $0.hasPrefix("cu.usbserial") || $0.hasPrefix("cu.usbmodem") ||
                    $0.hasPrefix("tty.usbserial") || $0.hasPrefix("tty.usbmodem")
                }
                .map { "/dev/\($0)" }
                .sorted()
            serialPaths = ports
            if !ports.contains(selectedSerialPath) { selectedSerialPath = ports.first ?? "" }
            log("Serial Refresh", "Found \(ports.count) device(s)")
        } catch {
            serialPaths = []
            selectedSerialPath = ""
            log("Serial Refresh", error.localizedDescription)
        }
    }

    func connect() {
        guard !selectedSerialPath.isEmpty else { showMessage("Please select a Serial Path."); return }
        guard let timeout = validatedTimeout() else { return }
        if api == nil {
            guard let wrapper = BoxControlLibraryC(dylibRelativePath: libraryPath), wrapper.create() else {
                showMessage("Unable to initialize BoxControl library.")
                return
            }
            api = wrapper
        }
        guard let api else { showMessage("BoxControl library is unavailable."); return }
        let port = selectedSerialPath
        let baud = selectedRate
        runCommand("Connect : Port : \(port) : Baud Rate : \(baud) : Timeout : \(timeout) ms", work: {
            api.connectMcu(port, baud, timeout)
        }) { [weak self] response in
            self?.isConnected = BoxControlLibraryC.isSuccessResponse(response)
        }
    }

    func disconnect() {
        withAPI { [weak self] api in
            self?.runCommand("Disconnect", work: { api.closeConnect() }) { response in
                if BoxControlLibraryC.isSuccessResponse(response) { self?.isConnected = false }
            }
        }
    }

    // MARK: - 도어와 실린더

    func doorAction(_ action: BoxDoorAction) {
        withAPI { [weak self] api in
            self?.runCommand(action == .open ? "Door Open" : "Door Close", work: { api.rfBoxControl(action) }) { response in
                if action == .open { self?.doorOpenStatus = self?.display(response) ?? response }
                else { self?.doorCloseStatus = self?.display(response) ?? response }
            }
        }
    }

    func readDoorStatus() {
        withAPI { [weak self] api in
            self?.runCommand("Door Status", work: {
                let result = api.checkDoorStatus()
                return BoxControlLibraryC.isSuccessResponse(result.response) ? (result.status?.displayName ?? "Unknown") : result.response
            }) { response in self?.doorReadStatus = response }
        }
    }

    func cylinderAction(_ direction: CylinderDirection) {
        withAPI { [weak self] api in
            self?.runCommand(direction == .plugIn ? "Cylinder Plug In" : "Cylinder Plug Out", work: {
                api.cylinderAction(direction)
            }) { response in
                if direction == .plugIn { self?.cylinderInStatus = self?.display(response) ?? response }
                else { self?.cylinderOutStatus = self?.display(response) ?? response }
            }
        }
    }

    func readCylinderStatus() {
        withAPI { [weak self] api in
            self?.runCommand("Cylinder Status", work: {
                let result = api.getCylinderStatus()
                return BoxControlLibraryC.isSuccessResponse(result.response) ? (result.status?.displayName ?? "Unknown") : result.response
            }) { response in self?.cylinderReadStatus = response }
        }
    }

    // MARK: - 모터 위치와 속도

    /// 상대 이동과 절대 이동은 같은 C API를 사용하며 마지막 플래그 값으로 동작을 구분한다.
    func relativeMove(axis: Int32, text: String, positive: Bool) {
        guard let value = Double(text.trimmingCharacters(in: .whitespacesAndNewlines)), value.isFinite, value != 0 else {
            showMessage("Enter a non-zero relative distance.")
            return
        }
        let distance = positive ? abs(value) : -abs(value)
        withAPI { [weak self] api in
            self?.runCommand("Relative Move : \(self?.motorName(axis) ?? "Axis \(axis)") : \(self?.format(distance) ?? String(distance))", work: {
                api.moveToCoordinate(axis, distance, absoluteMove: 0)
            })
        }
    }

    func absoluteMove(axis: Int32, text: String) {
        guard let value = Double(text.trimmingCharacters(in: .whitespacesAndNewlines)), value.isFinite else {
            showMessage("Enter a valid absolute position.")
            return
        }
        withAPI { [weak self] api in
            self?.runCommand("Pos Move : \(self?.motorName(axis) ?? "Axis \(axis)") : \(self?.format(value) ?? String(value))", work: {
                api.moveToCoordinate(axis, value, absoluteMove: 1)
            })
        }
    }

    func readPosition(axis: Int32, update: @escaping (String) -> Void) {
        withAPI { [weak self] api in
            self?.runCommand("GetCurPos : \(self?.motorName(axis) ?? "Axis \(axis)")", work: {
                let result = api.getAxisPosition(axis)
                return BoxControlLibraryC.isSuccessResponse(result.response) ? (self?.format(result.position) ?? String(result.position)) : result.response
            }) { response in
                if Double(response) != nil { update(response) }
            }
        }
    }

    func getSpeed(axis: Int32, update: @escaping (String) -> Void) {
        withAPI { [weak self] api in
            self?.runCommand("Get Speed : \(self?.motorName(axis) ?? "Axis \(axis)")", work: {
                let result = api.querySpeed(axis)
                return result.speed.map { String($0) } ?? result.response
            }) { response in
                if Int32(response) != nil { update(response) }
            }
        }
    }

    func setSpeed(axis: Int32, text: String) {
        guard let speed = Int32(text.trimmingCharacters(in: .whitespacesAndNewlines)), speed > 0 else {
            showMessage("Enter a valid positive Speed value.")
            return
        }
        withAPI { [weak self] api in
            self?.runCommand("Set Speed : \(self?.motorName(axis) ?? "Axis \(axis)") : \(speed)", work: {
                api.setSpeed(axis, speed: speed)
            })
        }
    }

    func runHome() {
        guard let timeout = validatedTimeout() else { return }
        withAPI { [weak self] api in
            self?.runCommand("Home : Timeout : \(timeout) ms", work: { api.goHome(timeout: timeout) }) { response in
                self?.homeStatus = self?.display(response) ?? response
            }
        }
    }

    func runFixtureReset() {
        guard let timeout = validatedTimeout() else { return }
        withAPI { [weak self] api in
            self?.runCommand("Fixture Reset : Timeout : \(timeout) ms", work: { api.fixtureReset(timeout: timeout) }) { response in
                self?.resetStatus = self?.display(response) ?? response
            }
        }
    }

    // MARK: - 공통 실행과 결과 처리

    func motorName(_ axis: Int32) -> String {
        switch axis {
        case 0: return "Motor 1 – X"
        case 1: return "Motor 2 – Y"
        case 3: return "Motor 3 – Z"
        case 2: return "Motor 4 – U"
        default: return "Axis \(axis)"
        }
    }

    func showMessage(_ text: String) {
        alertText = text
        showAlert = true
        log("Validation", text)
    }

    private func validatedTimeout() -> Int? {
        guard let timeout = Int(timeoutText), timeout > 0, timeout <= Int(Int32.max) else {
            showMessage("Enter a valid timeout in milliseconds.")
            return nil
        }
        return timeout
    }

    private func withAPI(_ action: @escaping (BoxControlLibraryC) -> Void) {
        guard isConnected, let api else { showMessage("Connect the box first."); return }
        action(api)
    }

    /// 시간이 걸리는 장비 호출은 백그라운드에서 실행하고 UI 상태 변경은 메인 큐에서 처리한다.
    private func runCommand(_ name: String, work: @escaping () -> String, complete: @escaping (String) -> Void = { _ in }) {
        guard !isRunning else { return }
        isRunning = true
        logManager.record(name)
        DispatchQueue.global(qos: .userInitiated).async { [weak self] in
            let response = work()
            DispatchQueue.main.async {
                complete(response)
                self?.log(name, response)
                self?.isRunning = false
            }
        }
    }

    private func log(_ name: String, _ response: String) {
        responseText = "[BoxControl] \(name) - Response: \(response)"
        print(responseText)
        logManager.record("\(name) : Response : \(response)")
    }

    private func display(_ response: String) -> String {
        BoxControlLibraryC.isSuccessResponse(response) ? "OK" : response
    }

    private func format(_ value: Double) -> String {
        if value.isFinite, value >= Double(Int.min), value <= Double(Int.max), value.rounded() == value {
            return String(Int(value))
        }
        return String(format: "%.3f", value)
    }
}
