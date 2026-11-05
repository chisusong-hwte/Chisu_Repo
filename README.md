# Chisu_Repo

이 저장소는 mmWave Box Control 프로젝트의 소스 관리 위치입니다.

| 폴더 | 역할 |
| --- | --- |
| `mmWaveUI_mac/` | macOS UI 앱과 Xcode 프로젝트. 앱 수정은 이 폴더에서 합니다. |
| `BoxControlLibrary/` | 장비 제어 API의 C++ 원본과 Swift Package. API 수정은 이 폴더에서 합니다. |

UI 프로젝트는 `mmWaveUI_mac/mmWave_BoxControl.xcodeproj`를 열어 작업합니다. 앱은 현재 `mmWaveUI_mac/dist/libBoxControlLibrary.dylib`을 사용합니다. API 소스를 수정한 뒤에는 라이브러리를 다시 빌드하고 앱의 `dist` 파일을 갱신해야 UI 실행 결과에도 변경이 반영됩니다.

빌드 산출물과 실행 로그는 Git에 올리지 않습니다. 소스 변경은 빌드 또는 관련 검증 후 커밋하고 `main` 브랜치에 푸시합니다.
