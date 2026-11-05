import SwiftUI
import AppKit

/// 로그 저장 위치를 선택하고 Finder에서 여는 Log Setting 탭이다.
/// 파일 생성과 실제 기록은 LogManager가 담당하고, 이 화면은 사용자 선택만 전달한다.
struct LogSettingTabView: View {
    @ObservedObject var logManager: LogManager
    let showMessage: (String) -> Void

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            panel("Save Log Path", icon: "folder", width: 1200, height: 240) {
                HStack(spacing: 16) {
                    rowLabel("Log Path", width: 160)
                    TextField("Select Log Folder", text: .constant(logManager.folderPath))
                        .textFieldStyle(.roundedBorder).frame(width: 380, height: 30).disabled(true)
                    actionButton("...", width: 48, logName: "Select Log Folder") { selectLogFolder() }
                    actionButton("Open Folder", width: 110) { openLogFolder() }
                    Spacer()
                }
                .padding(.top, 10).padding(.leading, 35)
            }
            Spacer(minLength: 0)
        }
        .padding(20)
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
    }

    private func selectLogFolder() {
        let openPanel = NSOpenPanel()
        openPanel.title = "Select Log Folder"
        openPanel.message = "Select a folder to save the system log."
        openPanel.canChooseDirectories = true
        openPanel.canChooseFiles = false
        openPanel.allowsMultipleSelection = false
        openPanel.canCreateDirectories = true
        openPanel.prompt = "Select"
        guard openPanel.runModal() == .OK, let url = openPanel.url else {
            logManager.record("Log Folder Selection Cancelled")
            return
        }
        logManager.record("Log Folder Selected : \(url.standardizedFileURL.path)")
        do {
            try logManager.prepare(folderURL: url)
        } catch {
            showMessage(error.localizedDescription)
        }
    }

    private func openLogFolder() {
        guard !logManager.folderPath.isEmpty else {
            showMessage("Please select a Log Folder first.")
            return
        }
        let folderURL = URL(fileURLWithPath: logManager.folderPath, isDirectory: true)
        var isDirectory: ObjCBool = false
        guard FileManager.default.fileExists(atPath: folderURL.path, isDirectory: &isDirectory), isDirectory.boolValue else {
            showMessage("Log Folder does not exist.")
            return
        }
        let opened = NSWorkspace.shared.open(folderURL)
        logManager.record("Open Log Folder : \(folderURL.path) : Response : \(opened ? "Opened" : "Failed")")
    }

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

    private func actionButton(_ title: String, width: CGFloat, logName: String? = nil, action: @escaping () -> Void) -> some View {
        Button(action: {
            logManager.record("Button Clicked : \(logName ?? title)")
            action()
        }) {
            Text(title).font(.system(size: 11, weight: .semibold)).foregroundColor(.white)
                .lineLimit(1).frame(width: width, height: 25).background(AppTheme.deepBlue)
                .clipShape(RoundedRectangle(cornerRadius: 5))
        }
        .buttonStyle(.plain)
    }
}
