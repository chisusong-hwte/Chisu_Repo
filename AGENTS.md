# 이 저장소의 작업 기준

- 이 저장소의 `mmWaveUI_mac/`이 macOS 앱의 유일한 작업 원본이다. 데스크톱의 이전 프로젝트 폴더는 백업이며 수정하지 않는다.
- `BoxControlLibrary/`는 장비 제어 API의 원본이다. API를 수정하면 필요한 빌드를 확인하고 UI가 사용하는 `mmWaveUI_mac/dist/libBoxControlLibrary.dylib`도 갱신한다.
- UI와 장비 기능, 기존 로그 동작을 유지하면서 요청한 범위만 수정한다. 주석은 이해에 도움이 되는 내용을 한글로 쓰고 무의미한 빈 줄을 늘리지 않는다.
- 변경 후 관련 빌드 또는 검증을 실행하고, 완료된 변경은 Git에 커밋한 뒤 `origin/main`으로 푸시한다. 푸시 실패 시 완료로 보고하지 말고 이유를 알린다.
- `.build`, `Build`, `xcuserdata`, 실행 로그, `.DS_Store`는 저장소에 추가하지 않는다.
