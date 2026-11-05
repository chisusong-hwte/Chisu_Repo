import SwiftUI

/// 여러 탭에서 같은 색상과 크기를 재사용하기 위한 UI 기준값이다.
/// 디자인을 바꿀 때 이 파일의 값만 수정하면 각 화면을 일일이 찾아다닐 필요가 없다.
enum AppTheme {
    static let deepBlue = Color(red: 0.06, green: 0.22, blue: 0.44)
    static let primaryBlue = Color(red: 0.10, green: 0.36, blue: 0.72)
    static let lightBlue = Color(red: 0.92, green: 0.96, blue: 1.00)
    static let pageBackground = Color(red: 0.95, green: 0.97, blue: 0.99)
    static let panelBorder = Color(red: 0.78, green: 0.85, blue: 0.93)
    static let textGray = Color(red: 0.36, green: 0.40, blue: 0.45)
    static let leftPanelWidth: CGFloat = 592
    static let rightPanelWidth: CGFloat = 592
    static let panelGap: CGFloat = 16
}
