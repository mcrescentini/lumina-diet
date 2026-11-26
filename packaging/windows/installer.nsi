; Diet Lumina installer (per-user, no admin rights, no file-type takeover).
Unicode true
!include "MUI2.nsh"
!ifndef VERSION
  !define VERSION "0.0.0"
!endif
Name "Diet Lumina"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\Diet Lumina"
RequestExecutionLevel user
SetCompressor /SOLID lzma
!define MUI_ICON "..\..\app\build\windows\icon.ico"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\DietLumina.exe"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Italian"
!insertmacro MUI_LANGUAGE "English"

Section "Install"
  SetOutPath "$INSTDIR"
  File /r "${SRC}\*.*"
  CreateShortCut "$SMPROGRAMS\Diet Lumina.lnk" "$INSTDIR\DietLumina.exe"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DietLumina" "DisplayName" "Diet Lumina"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DietLumina" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DietLumina" "Publisher" "Diet Lumina"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DietLumina" "DisplayIcon" "$INSTDIR\DietLumina.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DietLumina" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DietLumina" "NoModify" 1
  ; "Open with" entry only (never the default handler).
  WriteRegStr HKCU "Software\Classes\Applications\DietLumina.exe\shell\open\command" "" '"$INSTDIR\DietLumina.exe" "%1"'
  WriteRegStr HKCU "Software\Classes\Applications\DietLumina.exe\SupportedTypes" ".jpg" ""
  WriteRegStr HKCU "Software\Classes\Applications\DietLumina.exe\SupportedTypes" ".jpeg" ""
  WriteRegStr HKCU "Software\Classes\Applications\DietLumina.exe\SupportedTypes" ".heic" ""
  WriteRegStr HKCU "Software\Classes\Applications\DietLumina.exe\SupportedTypes" ".mp4" ""
  WriteRegStr HKCU "Software\Classes\Applications\DietLumina.exe\SupportedTypes" ".mov" ""
SectionEnd

Section "Uninstall"
  ExecWait '"$INSTDIR\dlumina-agent.exe" uninstall'
  Delete "$SMPROGRAMS\Diet Lumina.lnk"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\DietLumina"
  DeleteRegKey HKCU "Software\Classes\Applications\DietLumina.exe"
SectionEnd
