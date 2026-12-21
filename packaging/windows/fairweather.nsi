!include "MUI2.nsh"

Name "Fairweather 1.2.0"
OutFile "..\..\Fairweather-1.2.0-windows-x64-setup.exe"
InstallDir "$PROGRAMFILES64\Fairweather"
RequestExecutionLevel admin

!define MUI_ICON "..\..\data\fairweather.ico"
!define MUI_UNICON "..\..\data\fairweather.ico"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\..\LICENSE"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Section "Fairweather" SecMain
    SetOutPath "$INSTDIR"
    File /r "..\..\build-win\dist\*.*"
    WriteUninstaller "$INSTDIR\Uninstall.exe"

    CreateDirectory "$SMPROGRAMS\Fairweather"
    CreateShortcut "$SMPROGRAMS\Fairweather\Fairweather.lnk" "$INSTDIR\fairweather.exe" "" "$INSTDIR\fairweather.exe" 0
    CreateShortcut "$SMPROGRAMS\Fairweather\Uninstall Fairweather.lnk" "$INSTDIR\Uninstall.exe"
SectionEnd

Section "Desktop Shortcut" SecDesktop
    CreateShortcut "$DESKTOP\Fairweather.lnk" "$INSTDIR\fairweather.exe" "" "$INSTDIR\fairweather.exe" 0
SectionEnd

Section "Uninstall"
    Delete "$DESKTOP\Fairweather.lnk"
    RMDir /r "$SMPROGRAMS\Fairweather"
    RMDir /r "$INSTDIR"
SectionEnd
