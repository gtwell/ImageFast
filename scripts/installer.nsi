Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!ifndef PAYLOAD
!error "PAYLOAD is required"
!endif
Name "ImageFast"
OutFile "${OUTPUT}"
InstallDir "$LOCALAPPDATA\Programs\ImageFast"
InstallDirRegKey HKCU "Software\ImageFast" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma
!define MUI_ICON "..\assets\ImageFast.ico"
!define MUI_UNICON "..\assets\ImageFast.ico"
!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "SimpChinese"
Function .onInit
 ${IfNot} ${RunningX64}
  MessageBox MB_ICONSTOP "ImageFast 需要 64 位 Windows。"
  Abort
 ${EndIf}
 SetShellVarContext current
FunctionEnd
Section "ImageFast（必需）"
 SectionIn RO
 SetOutPath "$INSTDIR"
 File "${PAYLOAD}\ImageFast.exe"
 File "${PAYLOAD}\README.md"
 File "${PAYLOAD}\LICENSE"
 File "${PAYLOAD}\THIRD_PARTY_NOTICES.md"
 File "${PAYLOAD}\validation.md"
 File "${PAYLOAD}\branding-validation.md"
 File "${PAYLOAD}\browser-validation.md"
 File "${PAYLOAD}\workflow-validation.md"
 SetOutPath "$INSTDIR\licenses"
 File "${PAYLOAD}\licenses\*.txt"
 SetOutPath "$INSTDIR"
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 CreateDirectory "$SMPROGRAMS\ImageFast"
 CreateShortcut "$SMPROGRAMS\ImageFast\ImageFast.lnk" "$INSTDIR\ImageFast.exe"
 CreateShortcut "$SMPROGRAMS\ImageFast\卸载 ImageFast.lnk" "$INSTDIR\Uninstall.exe"
 WriteRegStr HKCU "Software\ImageFast" "InstallDir" "$INSTDIR"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ImageFast" "DisplayName" "ImageFast"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ImageFast" "DisplayVersion" "1.11.0"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ImageFast" "DisplayIcon" "$INSTDIR\ImageFast.exe"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ImageFast" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ImageFast" "UninstallString" '"$INSTDIR\Uninstall.exe"'
 WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ImageFast" "NoModify" 1
 WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ImageFast" "NoRepair" 1
 ; Register as an available handler. Windows keeps control of the user's default.
 WriteRegStr HKCU "Software\Classes\ImageFast.Image" "" "ImageFast 图片"
 WriteRegStr HKCU "Software\Classes\ImageFast.Image" "FriendlyTypeName" "ImageFast 图片"
 WriteRegStr HKCU "Software\Classes\ImageFast.Image\DefaultIcon" "" "$INSTDIR\ImageFast.exe,0"
 WriteRegStr HKCU "Software\Classes\ImageFast.Image\shell\open\command" "" '$\"$INSTDIR\ImageFast.exe$\" $\"%1$\"'
 WriteRegStr HKCU "Software\Classes\ImageFast.Zip" "" "ImageFast ZIP 图片集合"
 WriteRegStr HKCU "Software\Classes\ImageFast.Zip\DefaultIcon" "" "$INSTDIR\ImageFast.exe,0"
 WriteRegStr HKCU "Software\Classes\ImageFast.Zip\shell\open\command" "" '$\"$INSTDIR\ImageFast.exe$\" $\"%1$\"'
 WriteRegStr HKCU "Software\Classes\Applications\ImageFast.exe\SupportedTypes" ".zip" ""
 WriteRegStr HKCU "Software\ImageFast\Capabilities\FileAssociations" ".zip" "ImageFast.Zip"
 WriteRegStr HKCU "Software\Classes\.zip\OpenWithProgids" "ImageFast.Zip" ""
 WriteRegStr HKCU "Software\Classes\Applications\ImageFast.exe" "FriendlyAppName" "ImageFast"
 WriteRegStr HKCU "Software\Classes\Applications\ImageFast.exe\shell\open\command" "" '$\"$INSTDIR\ImageFast.exe$\" $\"%1$\"'
 WriteRegStr HKCU "Software\Classes\Applications\ImageFast.exe\SupportedTypes" ".jpg" ""
 WriteRegStr HKCU "Software\Classes\Applications\ImageFast.exe\SupportedTypes" ".jpeg" ""
 WriteRegStr HKCU "Software\Classes\Applications\ImageFast.exe\SupportedTypes" ".png" ""
 WriteRegStr HKCU "Software\Classes\Applications\ImageFast.exe\SupportedTypes" ".bmp" ""
 WriteRegStr HKCU "Software\Classes\Applications\ImageFast.exe\SupportedTypes" ".webp" ""
 WriteRegStr HKCU "Software\Classes\Applications\ImageFast.exe\SupportedTypes" ".gif" ""
 WriteRegStr HKCU "Software\ImageFast\Capabilities" "ApplicationName" "ImageFast"
 WriteRegStr HKCU "Software\ImageFast\Capabilities" "ApplicationDescription" "快速、轻量的图片查看与对比工具"
 WriteRegStr HKCU "Software\ImageFast\Capabilities" "ApplicationIcon" "$INSTDIR\ImageFast.exe,0"
 WriteRegStr HKCU "Software\ImageFast\Capabilities\FileAssociations" ".jpg" "ImageFast.Image"
 WriteRegStr HKCU "Software\ImageFast\Capabilities\FileAssociations" ".jpeg" "ImageFast.Image"
 WriteRegStr HKCU "Software\ImageFast\Capabilities\FileAssociations" ".png" "ImageFast.Image"
 WriteRegStr HKCU "Software\ImageFast\Capabilities\FileAssociations" ".bmp" "ImageFast.Image"
 WriteRegStr HKCU "Software\ImageFast\Capabilities\FileAssociations" ".webp" "ImageFast.Image"
 WriteRegStr HKCU "Software\ImageFast\Capabilities\FileAssociations" ".gif" "ImageFast.Image"
 WriteRegStr HKCU "Software\RegisteredApplications" "ImageFast" "Software\ImageFast\Capabilities"
 WriteRegStr HKCU "Software\Classes\.jpg\OpenWithProgids" "ImageFast.Image" ""
 WriteRegStr HKCU "Software\Classes\.jpeg\OpenWithProgids" "ImageFast.Image" ""
 WriteRegStr HKCU "Software\Classes\.png\OpenWithProgids" "ImageFast.Image" ""
 WriteRegStr HKCU "Software\Classes\.bmp\OpenWithProgids" "ImageFast.Image" ""
 WriteRegStr HKCU "Software\Classes\.webp\OpenWithProgids" "ImageFast.Image" ""
 WriteRegStr HKCU "Software\Classes\.gif\OpenWithProgids" "ImageFast.Image" ""
 System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd
Section /o "桌面快捷方式"
 CreateShortcut "$DESKTOP\ImageFast.lnk" "$INSTDIR\ImageFast.exe"
SectionEnd
Section "Uninstall"
 SetShellVarContext current
 Delete "$INSTDIR\ImageFast.exe"
 Delete "$INSTDIR\README.md"
 Delete "$INSTDIR\validation.md"
 Delete "$INSTDIR\branding-validation.md"
 Delete "$INSTDIR\LICENSE"
 Delete "$INSTDIR\THIRD_PARTY_NOTICES.md"
 Delete "$INSTDIR\browser-validation.md"
 Delete "$INSTDIR\workflow-validation.md"
 Delete "$INSTDIR\feature-validation.md"
 Delete "$INSTDIR\zip-validation.md"
 Delete "$INSTDIR\licenses\miniz.txt"
 Delete "$INSTDIR\licenses\libwebp.txt"
 Delete "$INSTDIR\licenses\libwebp-patents.txt"
 Delete "$INSTDIR\licenses\zig.txt"
 Delete "$INSTDIR\licenses\libcxx.txt"
 Delete "$INSTDIR\licenses\libcxxabi.txt"
 Delete "$INSTDIR\licenses\libunwind.txt"
 Delete "$INSTDIR\licenses\mingw.txt"
 RMDir "$INSTDIR\licenses"
 Delete "$INSTDIR\Uninstall.exe"
 Delete "$SMPROGRAMS\ImageFast\ImageFast.lnk"
 Delete "$SMPROGRAMS\ImageFast\卸载 ImageFast.lnk"
 RMDir "$SMPROGRAMS\ImageFast"
 Delete "$DESKTOP\ImageFast.lnk"
 DeleteRegValue HKCU "Software\Classes\.jpg\OpenWithProgids" "ImageFast.Image"
 DeleteRegValue HKCU "Software\Classes\.jpeg\OpenWithProgids" "ImageFast.Image"
 DeleteRegValue HKCU "Software\Classes\.png\OpenWithProgids" "ImageFast.Image"
 DeleteRegValue HKCU "Software\Classes\.bmp\OpenWithProgids" "ImageFast.Image"
 DeleteRegValue HKCU "Software\Classes\.webp\OpenWithProgids" "ImageFast.Image"
 DeleteRegValue HKCU "Software\Classes\.gif\OpenWithProgids" "ImageFast.Image"
 DeleteRegKey /ifempty HKCU "Software\Classes\.jpg\OpenWithProgids"
 DeleteRegKey /ifempty HKCU "Software\Classes\.jpeg\OpenWithProgids"
 DeleteRegKey /ifempty HKCU "Software\Classes\.png\OpenWithProgids"
 DeleteRegKey /ifempty HKCU "Software\Classes\.bmp\OpenWithProgids"
 DeleteRegKey /ifempty HKCU "Software\Classes\.webp\OpenWithProgids"
 DeleteRegKey /ifempty HKCU "Software\Classes\.gif\OpenWithProgids"
 DeleteRegKey HKCU "Software\Classes\Applications\ImageFast.exe"
 DeleteRegKey HKCU "Software\Classes\ImageFast.Image"
 DeleteRegKey HKCU "Software\Classes\ImageFast.Zip"
 DeleteRegValue HKCU "Software\Classes\.zip\OpenWithProgids" "ImageFast.Zip"
 DeleteRegKey /ifempty HKCU "Software\Classes\.zip\OpenWithProgids"
 DeleteRegValue HKCU "Software\RegisteredApplications" "ImageFast"
 DeleteRegKey HKCU "Software\ImageFast"
 DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\ImageFast"
 System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
 ; Keep user settings and any unrelated files. Never recursively remove the directory.
 RMDir "$INSTDIR"
SectionEnd
