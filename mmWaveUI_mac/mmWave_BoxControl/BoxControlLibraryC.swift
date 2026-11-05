
import Foundation
import Darwin

// MARK: - API Enums

enum BoxDoorAction: Int32 {
    case open = 0
    case close = 1
}

enum CylinderDirection: Int32 {
    case plugIn = 3
    case plugOut = 4
}

enum InitialModel: String, CaseIterable, Identifiable {
    case horn = "HORN"
    case t877 = "T877"
    var id: String { rawValue }
}

enum BoxRFBoxControl: Int32 {
    case openDoor = 0
    case closeDoor = 1
    case doorIsOpen = 2
    case doorIsClose = 3
    case doorIsInit = 4

    var displayName: String {
        switch self {
        case .openDoor: return "OpenDoor"
        case .closeDoor: return "CloseDoor"
        case .doorIsOpen: return "DoorIsOpen"
        case .doorIsClose: return "DoorIsClose"
        case .doorIsInit: return "DoorIsInit"
        }
    }
}

enum SensorStatus: Int32 {
    case low = 0
    case high = 1
    case initial = -1

    var displayName: String {
        switch self {
        case .low: return "LowLevel"
        case .high: return "HighLevel"
        case .initial: return "InitLevel"
        }
    }
}

struct CoordinatePoint {
    var x: Double = 0
    var y: Double = 0
    var z: Double = 0
    var u: Double = 0
}

// MARK: - BoxControl Library Wrapper

final class BoxControlLibraryC {
    private var dylibHandle: UnsafeMutableRawPointer?
    private var boxHandle: UnsafeMutableRawPointer?

    init?(dylibRelativePath: String) {
        guard let handle = Self.loadLibrary(
            relativePath: dylibRelativePath
        ) else {
            print("[BoxControl] Failed to load dylib")
            return nil
        }
        dylibHandle = handle
        print("[BoxControl] dylib loaded")
    }

    deinit {
        if boxHandle != nil {
            destroy()
        }
        if let dylibHandle {
            dlclose(dylibHandle)
        }
    }

    // MARK: - Library Load

    private static func loadLibrary(
        relativePath: String
    ) -> UnsafeMutableRawPointer? {
        let manager = FileManager.default
        var candidates: [String] = []

        if let url = Bundle.main.resourceURL {
            candidates.append(
                url.appendingPathComponent(relativePath).path
            )
        }

        candidates.append(
            Bundle.main.bundleURL
                .appendingPathComponent("Contents/Frameworks")
                .appendingPathComponent(relativePath).path
        )
        candidates.append(
            Bundle.main.bundleURL
                .appendingPathComponent(
                    "Contents/Frameworks/libBoxControlLibrary.dylib"
                ).path
        )
        candidates.append(
            Bundle.main.bundleURL
                .appendingPathComponent(relativePath).path
        )
        candidates.append(
            manager.currentDirectoryPath + "/" + relativePath
        )

        for path in candidates {
            guard manager.fileExists(atPath: path) else {
                continue
            }

            dlerror()
            if let handle = dlopen(
                path,
                RTLD_NOW | RTLD_LOCAL
            ) {
                print("[BoxControl] dylib found: \(path)")
                return handle
            }

            if let error = dlerror() {
                print(
                    "[BoxControl] dlopen error: \(String(cString: error))"
                )
            }
        }

        print("[BoxControl] dylib file not found")
        return nil
    }

    // MARK: - Symbol

    private func symbol(
        _ name: String
    ) -> UnsafeMutableRawPointer? {
        guard let dylibHandle else {
            return nil
        }

        dlerror()
        guard let value = dlsym(dylibHandle, name) else {
            if let error = dlerror() {
                print(
                    "[BoxControl] dlsym error [\(name)]: \(String(cString: error))"
                )
            } else {
                print("[BoxControl] Symbol not found: \(name)")
            }
            return nil
        }
        return value
    }

    // MARK: - Common

    private func convertResponse(
        _ response: UnsafePointer<CChar>?
    ) -> String {
        guard let response else { return "nil" }
        return String(cString: response)
    }

    static func isSuccessResponse(
        _ response: String
    ) -> Bool {
        let value = response
            .trimmingCharacters(in: .whitespacesAndNewlines)
            .lowercased()

        return value.isEmpty ||
               value == "ok" ||
               value == "success"
    }

    private func callHandleOnlyAPI(
        _ name: String
    ) -> String {
        guard let boxHandle else {
            return "BCL_Create is required"
        }
        guard let symbol = symbol(name) else {
            return "\(name) not found"
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )
        return convertResponse(function(boxHandle))
    }

    // MARK: - Create / Destroy

    @discardableResult
    func create() -> Bool {
        if boxHandle != nil { return true }

        guard let symbol = symbol("BCL_Create") else {
            return false
        }

        typealias Function = @convention(c) ()
            -> UnsafeMutableRawPointer?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )
        boxHandle = function()

        guard boxHandle != nil else {
            print("[BoxControl] BCL_Create failed")
            return false
        }

        print("[BoxControl] BCL_Create success")
        return true
    }

    func destroy() {
        guard let boxHandle,
              let symbol = symbol("BCL_Destroy") else {
            return
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?
        ) -> Void

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )
        function(boxHandle)
        self.boxHandle = nil
        print("[BoxControl] BCL_Destroy")
    }

    // MARK: - Version

    func getVersion() -> String {
        guard let symbol = symbol("BCL_GetVersion") else {
            return "BCL_GetVersion not found"
        }

        typealias Function = @convention(c) ()
            -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )
        return convertResponse(function())
    }

    // MARK: - Connection

    func connectMcu(
        _ serialName: String,
        _ rate: Int,
        _ timeout: Int
    ) -> String {
        guard let boxHandle else {
            return "BCL_Create is required"
        }
        guard let symbol = symbol("BCL_ConnectMcu") else {
            return "BCL_ConnectMcu not found"
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            UnsafePointer<CChar>?,
            Int32,
            Int32
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        let response = serialName.withCString {
            function(
                boxHandle,
                $0,
                Int32(rate),
                Int32(timeout)
            )
        }

        let result = convertResponse(response)
        print(
            "[BoxControl] Connect - Serial:\(serialName), Baud:\(rate), Timeout:\(timeout), Response:\(result)"
        )
        return result
    }

    func closeConnect() -> String {
        let result = callHandleOnlyAPI(
            "BCL_CloseConnect"
        )
        print(
            "[BoxControl] CloseConnect - Response:\(result)"
        )
        return result
    }

    // MARK: - Door Control

    func rfBoxControl(
        _ action: BoxDoorAction
    ) -> String {
        guard let boxHandle else {
            return "BCL_Create is required"
        }
        guard let symbol = symbol("BCL_RFBoxControl") else {
            return "BCL_RFBoxControl not found"
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            Int32
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )
        let result = convertResponse(
            function(boxHandle, action.rawValue)
        )
        print(
            "[BoxControl] Door Control - Action:\(action.rawValue), Response:\(result)"
        )
        return result
    }

    func checkDoorStatus() -> (
        response: String,
        status: BoxRFBoxControl?
    ) {
        guard let boxHandle else {
            return ("BCL_Create is required", nil)
        }
        guard let symbol = symbol(
            "BCL_CheckDoorStatus"
        ) else {
            return ("BCL_CheckDoorStatus not found", nil)
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            UnsafeMutablePointer<Int32>?
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        var value: Int32 = 4
        let response = withUnsafeMutablePointer(
            to: &value
        ) {
            function(boxHandle, $0)
        }

        let result = convertResponse(response)
        let status = BoxRFBoxControl(rawValue: value)

        print(
            "[BoxControl] Door Status - Status:\(status?.displayName ?? "Unknown"), Response:\(result)"
        )
        return (result, status)
    }

    // MARK: - Cylinder Control

    func cylinderAction(
        _ direction: CylinderDirection
    ) -> String {
        guard let boxHandle else {
            return "BCL_Create is required"
        }
        guard let symbol = symbol(
            "BCL_CylinderAction"
        ) else {
            return "BCL_CylinderAction not found"
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            Int32,
            Int32
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        let result = convertResponse(
            function(boxHandle, 0, direction.rawValue)
        )
        print(
            "[BoxControl] Cylinder - Direction:\(direction.rawValue), Response:\(result)"
        )
        return result
    }

    func getCylinderStatus() -> (
        response: String,
        status: SensorStatus?
    ) {
        guard let boxHandle else {
            return ("BCL_Create is required", nil)
        }
        guard let symbol = symbol(
            "BCL_GetSensorStateus"
        ) else {
            return ("BCL_GetSensorStateus not found", nil)
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            Int32,
            UnsafeMutablePointer<Int32>?
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        var value: Int32 = -1
        let response = withUnsafeMutablePointer(
            to: &value
        ) {
            function(boxHandle, 0, $0)
        }

        let result = convertResponse(response)
        let status = SensorStatus(rawValue: value)

        print(
            "[BoxControl] Cylinder Status - Status:\(status?.displayName ?? "Unknown"), Response:\(result)"
        )
        return (result, status)
    }

    // MARK: - Motor Move

    // Relative = 0 / Absolute = 1
    // X = 0 / Y = 1 / U = 2 / Z = 3

    func moveToCoordinate(
        _ axis: Int32,
        _ value: Double,
        absoluteMove: Int32 = 1
    ) -> String {
        guard let boxHandle else {
            return "BCL_Create is required"
        }
        guard let symbol = symbol(
            "BCL_MoveToCoordiante"
        ) else {
            return "BCL_MoveToCoordiante not found"
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            Int32,
            Double,
            Int32
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        let result = convertResponse(
            function(
                boxHandle,
                axis,
                value,
                absoluteMove
            )
        )

        print(
            "[BoxControl] Motor Move - Axis:\(axis), Position:\(value), Option:\(absoluteMove), Response:\(result)"
        )
        return result
    }

    // MARK: - Motor Position

    func getAxisPosition(
        _ axis: Int32
    ) -> (
        response: String,
        position: Double
    ) {
        guard let boxHandle else {
            return ("BCL_Create is required", 0)
        }
        guard let symbol = symbol(
            "BCL_GetAxisPosition"
        ) else {
            return ("BCL_GetAxisPosition not found", 0)
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            Int32,
            UnsafeMutablePointer<Double>?
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        var position = 0.0
        let response = withUnsafeMutablePointer(
            to: &position
        ) {
            function(boxHandle, axis, $0)
        }

        let result = convertResponse(response)
        print(
            "[BoxControl] Position Read - Axis:\(axis), Position:\(position), Response:\(result)"
        )
        return (result, position)
    }

    // MARK: - Speed Setting

    func setSpeed(
        _ axis: Int32,
        speed: Int32
    ) -> String {
        guard let boxHandle else {
            return "BCL_Create is required"
        }
        guard let symbol = symbol("BCL_SetSpeed") else {
            return "BCL_SetSpeed not found"
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            Int32,
            Int32
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        let result = convertResponse(
            function(boxHandle, axis, speed)
        )
        print(
            "[BoxControl] Set Speed - Axis:\(axis), Speed:\(speed), Response:\(result)"
        )
        return result
    }

    func querySpeed(
        _ axis: Int32
    ) -> (
        response: String,
        speed: Int32?
    ) {
        guard let boxHandle else {
            return ("BCL_Create is required", nil)
        }
        guard let symbol = symbol(
            "BCL_QuerySpeed"
        ) else {
            return ("BCL_QuerySpeed not found", nil)
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            Int32,
            UnsafeMutablePointer<Int32>?
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        var speed: Int32 = 0
        let response = withUnsafeMutablePointer(
            to: &speed
        ) {
            function(boxHandle, axis, $0)
        }

        let result = convertResponse(response)
        print(
            "[BoxControl] Query Speed - Axis:\(axis), Speed:\(speed), Response:\(result)"
        )

        return (
            result,
            Self.isSuccessResponse(result) ? speed : nil
        )
    }

    // MARK: - Home

    func goHome(timeout: Int) -> String {
        guard let boxHandle else {
            return "BCL_Create is required"
        }
        guard let symbol = symbol("BCL_GoHome") else {
            return "BCL_GoHome not found"
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            Int32
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        let result = convertResponse(
            function(boxHandle, Int32(timeout))
        )
        print(
            "[BoxControl] Go Home - Timeout:\(timeout), Response:\(result)"
        )
        return result
    }

    // MARK: - Fixture Reset

    func fixtureReset(timeout: Int) -> String {
        guard let boxHandle else {
            return "BCL_Create is required"
        }
        guard let symbol = symbol(
            "BCL_FixtureReset"
        ) else {
            return "BCL_FixtureReset not found"
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            Int32
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        let result = convertResponse(
            function(boxHandle, Int32(timeout))
        )
        print(
            "[BoxControl] Fixture Reset - Timeout:\(timeout), Response:\(result)"
        )
        return result
    }

    // MARK: - Finish Test

    func finishTest() -> String {
        let result = callHandleOnlyAPI(
            "BCL_FinishTest"
        )
        print(
            "[BoxControl] Finish Test - Response:\(result)"
        )
        return result
    }

    // MARK: - Initial Test

    func initialTestMove(
        _ model: InitialModel
    ) -> String {
        let name = model == .horn
            ? "BCL_InitialTest_HORN"
            : "BCL_InitialTest_T877"

        let result = callHandleOnlyAPI(name)
        print(
            "[BoxControl] Initial Test Move - Model:\(model.rawValue), Response:\(result)"
        )
        return result
    }

    func initialTestSave(
        _ model: InitialModel
    ) -> String {
        let name = model == .horn
            ? "BCL_InitialTest_SaveHORN"
            : "BCL_InitialTest_SaveT877"

        let result = callHandleOnlyAPI(name)
        print(
            "[BoxControl] Initial Test Save - Model:\(model.rawValue), Response:\(result)"
        )
        return result
    }

    func initialTestRead(
        _ model: InitialModel
    ) -> (
        response: String,
        point: CoordinatePoint?
    ) {
        guard let boxHandle else {
            return ("BCL_Create is required", nil)
        }

        let name = model == .horn
            ? "BCL_InitialTest_ReadHORN"
            : "BCL_InitialTest_ReadT877"

        guard let symbol = symbol(name) else {
            return ("\(name) not found", nil)
        }

        typealias Function = @convention(c) (
            UnsafeMutableRawPointer?,
            UnsafeMutableRawPointer?
        ) -> UnsafePointer<CChar>?

        let function = unsafeBitCast(
            symbol,
            to: Function.self
        )

        let values = UnsafeMutablePointer<Double>
            .allocate(capacity: 4)
        values.initialize(
            repeating: 0.0,
            count: 4
        )

        defer {
            values.deinitialize(count: 4)
            values.deallocate()
        }

        let response = function(
            boxHandle,
            UnsafeMutableRawPointer(values)
        )
        let result = convertResponse(response)

        guard Self.isSuccessResponse(result) else {
            print(
                "[BoxControl] Initial Test Read - Model:\(model.rawValue), Response:\(result)"
            )
            return (result, nil)
        }

        let point = CoordinatePoint(
            x: values[0],
            y: values[1],
            z: values[2],
            u: values[3]
        )

        print(
            "[BoxControl] Initial Test Read - Model:\(model.rawValue), X:\(point.x), Y:\(point.y), Z:\(point.z), U:\(point.u), Response:\(result)"
        )
        return (result, point)
    }
}
