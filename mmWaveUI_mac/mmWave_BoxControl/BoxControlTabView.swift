import SwiftUI

/// 첫 번째 BOX Control 탭의 화면만 담당한다.
/// 장비 동작은 BoxControlTabViewModel에 위임하므로 이 파일에서는 패널 배치와 입력 연결을 쉽게 확인할 수 있다.
struct BoxControlTabView: View {
    @ObservedObject var viewModel: BoxControlTabViewModel
    private let motorLabelWidth: CGFloat = 158
    private let motorButtonWidth: CGFloat = 69
    private let motorFieldWidth: CGFloat = 120
    private let motorActionGap: CGFloat = 13
    private let motorRowHeight: CGFloat = 26

    var body: some View {
        ScrollView([.vertical, .horizontal], showsIndicators: true) {
            VStack(alignment: .leading, spacing: 13) {
                HStack(alignment: .top, spacing: AppTheme.panelGap) {
                    connectPanel
                    HStack(alignment: .top, spacing: AppTheme.panelGap) { doorPanel; cylinderPanel }
                }
                HStack(alignment: .top, spacing: AppTheme.panelGap) { relativePanel; homeAndResetPanel }
                HStack(alignment: .top, spacing: AppTheme.panelGap) { absolutePanel; speedPanel }
                responsePanel
            }
            .padding(20)
            .frame(
                minWidth: AppTheme.leftPanelWidth + AppTheme.rightPanelWidth + AppTheme.panelGap + 40,
                maxHeight: .infinity,
                alignment: .topLeading
            )
        }
    }

    // MARK: - 장비 연결 패널

    private var connectPanel: some View {
        panel("Box Connect", icon: "cable.connector", width: AppTheme.leftPanelWidth, height: 180) {
            VStack(spacing: 5) {
                labeledRow("Serial Path") {
                    Picker("", selection: $viewModel.selectedSerialPath) {
                        if viewModel.serialPaths.isEmpty { Text("No Serial Device").tag("") }
                        else { ForEach(viewModel.serialPaths, id: \.self) { Text($0).tag($0) } }
                    }
                    .labelsHidden().frame(width: 240)
                    .onChange(of: viewModel.selectedSerialPath) { value in
                        viewModel.logManager.record("Serial Path Changed : \(value)")
                    }
                    Spacer(minLength: 0)
                    blueButton("Refresh", width: 100) { viewModel.refreshPorts() }
                }
                labeledRow("Baud Rate") {
                    Picker("", selection: $viewModel.selectedRate) {
                        ForEach(viewModel.rates, id: \.self) { Text("\($0)").tag($0) }
                    }
                    .labelsHidden().frame(width: 185)
                    .onChange(of: viewModel.selectedRate) { value in
                        viewModel.logManager.record("Baud Rate Changed : \(value)")
                    }
                    Spacer(minLength: 0)
                }
                labeledRow("TimeOut (ms)") {
                    TextField("15000", text: $viewModel.timeoutText)
                        .textFieldStyle(.roundedBorder).frame(width: 185)
                        .onChange(of: viewModel.timeoutText) { value in
                            viewModel.logManager.record("Timeout Changed : \(value)")
                        }
                    Spacer(minLength: 0)
                }
                labeledRow("Connection") {
                    Text(viewModel.isConnected ? "Connected" : "Disconnected")
                        .font(.system(size: 11))
                        .foregroundColor(viewModel.isConnected ? .green : AppTheme.textGray)
                    Spacer(minLength: 0)
                    blueButton(viewModel.isConnected ? "Disconnect" : "Connect", width: 110) {
                        if viewModel.isConnected { viewModel.disconnect() }
                        else { viewModel.connect() }
                    }
                }
            }
        }
    }

    // MARK: - 도어와 실린더 패널

    private var doorPanel: some View {
        panel("Door Control", icon: "door.left.hand.open", width: 288, height: 180) {
            VStack(spacing: 10) {
                statusRow("OPEN", status: viewModel.doorOpenStatus) { viewModel.doorAction(.open) }
                statusRow("Close", status: viewModel.doorCloseStatus) { viewModel.doorAction(.close) }
                statusRow("STATUS", status: viewModel.doorReadStatus, logName: "Door Status") { viewModel.readDoorStatus() }
            }
        }
    }

    private var cylinderPanel: some View {
        panel("Cylinder", icon: "arrow.up.and.down", width: 288, height: 180) {
            VStack(spacing: 10) {
                statusRow("Plug In", status: viewModel.cylinderInStatus) { viewModel.cylinderAction(.plugIn) }
                statusRow("Plug Out", status: viewModel.cylinderOutStatus) { viewModel.cylinderAction(.plugOut) }
                statusRow("STATUS", status: viewModel.cylinderReadStatus, logName: "Cylinder Status") { viewModel.readCylinderStatus() }
            }
        }
    }

    // MARK: - 모터 제어 패널

    private var relativePanel: some View {
        panel("Axis Relative Move", icon: "arrow.left.and.right", width: AppTheme.leftPanelWidth, height: 213) {
            VStack(spacing: 10) {
                relativeRow("Motor 1 - X", axis: 0, text: $viewModel.relativeX)
                relativeRow("Motor 2 - Y", axis: 1, text: $viewModel.relativeY)
                relativeRow("Motor 3 - Z", axis: 3, text: $viewModel.relativeZ)
                relativeRow("Motor 4 - U", axis: 2, text: $viewModel.relativeU)
            }
        }
    }

    private var homeAndResetPanel: some View {
        panel("Home / Fixture Reset", icon: "house", width: AppTheme.rightPanelWidth, height: 213) {
            HStack(spacing: 14) {
                rowLabel("Home", width: 75)
                blueButton("Move", width: 70, logName: "Home") { viewModel.runHome() }
                resultText(viewModel.homeStatus).frame(width: 65, alignment: .leading)
                rowLabel("Fixture Reset", width: 100)
                blueButton("Reset", width: 70) { viewModel.runFixtureReset() }
                resultText(viewModel.resetStatus)
                Spacer(minLength: 0)
            }
            .padding(.top, 12)
        }
    }

    private var absolutePanel: some View {
        panel("Axis Absolute Move", icon: "scope", width: AppTheme.leftPanelWidth, height: 213) {
            VStack(spacing: 10) {
                absoluteRow("Motor 1 - X", axis: 0, text: $viewModel.absoluteX)
                absoluteRow("Motor 2 - Y", axis: 1, text: $viewModel.absoluteY)
                absoluteRow("Motor 3 - Z", axis: 3, text: $viewModel.absoluteZ)
                absoluteRow("Motor 4 - U", axis: 2, text: $viewModel.absoluteU)
            }
        }
    }

    private var speedPanel: some View {
        panel("SPEED Setting", icon: "speedometer", width: AppTheme.rightPanelWidth, height: 213) {
            VStack(spacing: 10) {
                speedRow("Motor 1 - X", axis: 0, text: $viewModel.speedX)
                speedRow("Motor 2 - Y", axis: 1, text: $viewModel.speedY)
                speedRow("Motor 3 - Z", axis: 3, text: $viewModel.speedZ)
                speedRow("Motor 4 - U", axis: 2, text: $viewModel.speedU)
            }
        }
    }

    private var responsePanel: some View {
        panel(
            "Box Response",
            icon: "text.alignleft",
            width: AppTheme.leftPanelWidth + AppTheme.panelGap + AppTheme.rightPanelWidth,
            height: 105
        ) {
            ScrollView {
                Text(viewModel.responseText)
                    .font(.system(size: 12, design: .monospaced))
                    .foregroundColor(AppTheme.textGray).textSelection(.enabled)
                    .frame(maxWidth: .infinity, alignment: .topLeading)
            }
        }
    }

    // MARK: - BOX Control 탭 공통 UI

    /// 모든 제어 영역이 같은 제목 바, 테두리, 여백을 사용하도록 만드는 공통 패널이다.
    private func panel<Content: View>(
        _ title: String,
        icon: String,
        width: CGFloat,
        height: CGFloat,
        @ViewBuilder content: () -> Content
    ) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 7) {
                Image(systemName: icon).font(.system(size: 12)).foregroundColor(AppTheme.primaryBlue)
                Text(title).font(.system(size: 13, weight: .bold)).foregroundColor(AppTheme.deepBlue)
                Spacer()
            }
            .padding(.horizontal, 12).frame(height: 35).background(AppTheme.lightBlue)
            Rectangle().fill(AppTheme.panelBorder).frame(height: 1)
            content().padding(.horizontal, 13).padding(.vertical, 12)
                .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
        }
        .frame(width: width, height: height).background(Color.white)
        .clipShape(RoundedRectangle(cornerRadius: 8))
        .overlay(RoundedRectangle(cornerRadius: 8).stroke(AppTheme.panelBorder, lineWidth: 1))
    }

    private func rowLabel(_ title: String, width: CGFloat) -> some View {
        Text(title).font(.system(size: 11, weight: .semibold)).foregroundColor(AppTheme.deepBlue)
            .lineLimit(1).frame(width: width, alignment: .leading)
    }

    private func labeledRow<Content: View>(_ label: String, @ViewBuilder content: () -> Content) -> some View {
        HStack(spacing: 10) { rowLabel(label, width: 150); content() }.frame(height: motorRowHeight)
    }

    /// 버튼 클릭 자체를 먼저 로그에 남긴 뒤 실제 동작을 실행한다.
    private func blueButton(_ title: String, width: CGFloat, logName: String? = nil, action: @escaping () -> Void) -> some View {
        Button(action: {
            viewModel.logManager.record("Button Clicked : \(logName ?? title)")
            action()
        }) {
            Text(title).font(.system(size: 11, weight: .semibold)).foregroundColor(.white)
                .lineLimit(1).frame(width: width, height: 25).background(AppTheme.deepBlue)
                .clipShape(RoundedRectangle(cornerRadius: 5))
        }
        .buttonStyle(.plain).disabled(viewModel.isRunning).opacity(viewModel.isRunning ? 0.5 : 1)
    }

    private func resultText(_ value: String) -> some View {
        Text(value).font(.system(size: 10)).foregroundColor(value == "OK" ? .green : AppTheme.textGray)
            .lineLimit(1).truncationMode(.tail).help(value)
    }

    private func statusRow(_ title: String, status: String, logName: String? = nil, action: @escaping () -> Void) -> some View {
        HStack(spacing: 10) {
            blueButton(title, width: 110, logName: logName, action: action)
            resultText(status).frame(maxWidth: .infinity, alignment: .leading)
        }
        .frame(height: 27)
    }

    /// 네 모터 패널은 같은 열 너비를 사용해 버튼과 입력칸이 수직으로 정확히 정렬된다.
    private func relativeRow(_ label: String, axis: Int32, text: Binding<String>) -> some View {
        HStack(spacing: motorActionGap) {
            rowLabel(label, width: motorLabelWidth)
            blueButton("--", width: motorButtonWidth, logName: "Relative Move -- : \(viewModel.motorName(axis))") {
                viewModel.relativeMove(axis: axis, text: text.wrappedValue, positive: false)
            }
            TextField("Axis", text: text).textFieldStyle(.roundedBorder).frame(width: motorFieldWidth)
                .onChange(of: text.wrappedValue) { value in
                    viewModel.logManager.record("Relative Distance Changed : \(viewModel.motorName(axis)) : \(value)")
                }
            blueButton("++", width: motorButtonWidth, logName: "Relative Move ++ : \(viewModel.motorName(axis))") {
                viewModel.relativeMove(axis: axis, text: text.wrappedValue, positive: true)
            }
            Spacer(minLength: 0)
        }
        .frame(height: motorRowHeight)
    }

    private func absoluteRow(_ label: String, axis: Int32, text: Binding<String>) -> some View {
        HStack(spacing: motorActionGap) {
            rowLabel(label, width: motorLabelWidth)
            blueButton("Move", width: motorButtonWidth, logName: "Pos Move : \(viewModel.motorName(axis))") {
                viewModel.absoluteMove(axis: axis, text: text.wrappedValue)
            }
            TextField("Position", text: text).textFieldStyle(.roundedBorder).frame(width: motorFieldWidth)
                .onChange(of: text.wrappedValue) { value in
                    viewModel.logManager.record("Position Field Changed : \(viewModel.motorName(axis)) : \(value)")
                }
            blueButton("GetCurPos", width: 102, logName: "GetCurPos : \(viewModel.motorName(axis))") {
                viewModel.readPosition(axis: axis) { text.wrappedValue = $0 }
            }
            Spacer(minLength: 0)
        }
        .frame(height: motorRowHeight)
    }

    private func speedRow(_ label: String, axis: Int32, text: Binding<String>) -> some View {
        HStack(spacing: motorActionGap) {
            rowLabel(label, width: motorLabelWidth)
            blueButton("GET", width: motorButtonWidth, logName: "Get Speed : \(viewModel.motorName(axis))") {
                viewModel.getSpeed(axis: axis) { text.wrappedValue = $0 }
            }
            TextField("Speed", text: text).textFieldStyle(.roundedBorder).frame(width: motorFieldWidth)
                .onChange(of: text.wrappedValue) { value in
                    viewModel.logManager.record("Speed Field Changed : \(viewModel.motorName(axis)) : \(value)")
                }
            blueButton("SET", width: motorButtonWidth, logName: "Set Speed : \(viewModel.motorName(axis))") {
                viewModel.setSpeed(axis: axis, text: text.wrappedValue)
            }
            Spacer(minLength: 0)
        }
        .frame(height: motorRowHeight)
    }
}
