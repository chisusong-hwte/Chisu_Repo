import SwiftUI
import AppKit

/// 앱 전체의 뼈대를 구성한다.
/// 실제 탭 화면과 장비 동작은 각각의 전용 파일에 두고, 이 화면은 탭 선택과 공통 헤더만 관리한다.
struct ContentView: View {
    private enum MainTab: String, CaseIterable, Identifiable {
        case boxControl = "BOX Control"
        case calibration = "Cal"
        case calPosition = "Cal_Position"
        case logSetting = "Log Setting"
        var id: String { rawValue }
    }

    @State private var selectedTab: MainTab = .boxControl
    @StateObject private var logManager: LogManager
    @StateObject private var boxControl: BoxControlTabViewModel

    init() {
        // 두 객체가 같은 LogManager를 사용해야 모든 화면의 기록이 한 파일에 순서대로 저장된다.
        let logManager = LogManager()
        _logManager = StateObject(wrappedValue: logManager)
        _boxControl = StateObject(wrappedValue: BoxControlTabViewModel(logManager: logManager))
    }

    var body: some View {
        VStack(spacing: 0) {
            header
            tabSelector
            selectedTabView.frame(maxWidth: .infinity, maxHeight: .infinity)
        }
        .background(AppTheme.pageBackground)
        .frame(minWidth: 1260, minHeight: 800)
        .onAppear { boxControl.startApplication() }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.willTerminateNotification)) { _ in
            logManager.record("App Terminating : User : \(NSUserName())")
        }
        .alert("Box Control", isPresented: $boxControl.showAlert) {
            Button("OK", role: .cancel) { logManager.record("Alert Dismissed : \(boxControl.alertText)") }
        } message: {
            Text(boxControl.alertText)
        }
    }

    /// 앱 어느 탭에 있어도 연결 상태와 작업 진행 여부를 바로 확인할 수 있는 공통 헤더이다.
    private var header: some View {
        HStack(spacing: 12) {
            VStack(alignment: .leading, spacing: 2) {
                Text("mmWave Box Control").font(.system(size: 22, weight: .bold)).foregroundColor(.white)
                Text("Fixture Control & Calibration").font(.system(size: 12)).foregroundColor(.white.opacity(0.72))
            }
            Spacer()
            if boxControl.isRunning { ProgressView().controlSize(.small) }
            Circle().fill(boxControl.isConnected ? Color.green : Color.red).frame(width: 9, height: 9)
            Text(boxControl.isConnected ? "Connected" : "Disconnected")
                .font(.system(size: 12, weight: .semibold)).foregroundColor(.white)
        }
        .padding(.horizontal, 24).frame(height: 70)
        .background(LinearGradient(colors: [AppTheme.deepBlue, AppTheme.primaryBlue], startPoint: .leading, endPoint: .trailing))
    }

    private var tabSelector: some View {
        HStack {
            Spacer()
            Picker("", selection: $selectedTab) {
                ForEach(MainTab.allCases) { tab in Text(tab.rawValue).tag(tab) }
            }
            .pickerStyle(.segmented).labelsHidden().frame(width: 710)
            .onChange(of: selectedTab) { tab in logManager.record("Tab Selected : \(tab.rawValue)") }
            Spacer()
        }
        .padding(.vertical, 12).background(Color.white)
        .overlay(alignment: .bottom) { Rectangle().fill(AppTheme.panelBorder).frame(height: 1) }
    }

    /// 탭을 추가로 구현할 때는 이 switch에 해당 View만 연결하면 된다.
    @ViewBuilder
    private var selectedTabView: some View {
        switch selectedTab {
        case .boxControl:
            BoxControlTabView(viewModel: boxControl)
        case .logSetting:
            LogSettingTabView(logManager: logManager, showMessage: boxControl.showMessage)
        case .calibration:
            CalibrationTabView()
        case .calPosition:
            CalPositionTabView()
        }
    }
}

struct ContentView_Previews: PreviewProvider {
    static var previews: some View { ContentView() }
}
