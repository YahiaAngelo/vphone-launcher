; The installer for Windows, made by tools/windows/package.sh. For one user, without administrator rights: the program goes to AppData\Local\Programs, phones and iOS versions are elsewhere and stay.
Unicode true
SetCompressor /SOLID lzma
SetCompressorDictSize 64
!include MUI2.nsh
!include x64.nsh
!include WinVer.nsh
!include FileFunc.nsh
!define NAME "vPhone Launcher"
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\vPhone Launcher"
Name "${NAME}"
OutFile "${OUT}"
InstallDir "$LOCALAPPDATA\Programs\${NAME}"
InstallDirRegKey HKCU "${KEY}" "InstallLocation"
RequestExecutionLevel user
ManifestDPIAware true
BrandingText "${NAME} ${VERSION}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey ProductName "${NAME}"
VIAddVersionKey FileDescription "${NAME} setup"
VIAddVersionKey FileVersion "${VERSION}"
VIAddVersionKey ProductVersion "${VERSION}"
VIAddVersionKey LegalCopyright "GPL-3.0-or-later"
!define MUI_ICON "${FILES}\app\vphone.ico"
!define MUI_UNICON "${FILES}\app\vphone.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "Runs iPhones on this PC, and your apps on them.$\r$\n$\r$\nIt needs no administrator rights. iOS itself is not part of it: at the first start the app downloads it from Apple (11 GB), and needs some 45 GB of room for that.$\r$\n$\r$\n$_CLICK"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!define MUI_COMPONENTSPAGE_NODESC
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\build\app\vphone.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open ${NAME}"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

!macro ask WHAT TO
    nsExec::ExecToStack '"$INSTDIR\python\python.exe" -I -X utf8 "$INSTDIR\tools\windows\installed.py" ${WHAT}'
    Pop ${TO}
!macroend
!macro closed
    ${If} ${FileExists} "$INSTDIR\tools\windows\installed.py"
        !insertmacro ask busy $0
        Pop $1
        ${If} $0 != 0
            MessageBox MB_OK|MB_ICONEXCLAMATION "A phone or the app runs. Stop your phones, close ${NAME}, then try again." /SD IDOK
            SetErrorLevel 3
            Abort "A phone or the app runs"
        ${EndIf}
    ${EndIf}
!macroend

Function .onInit
    ${IfNot} ${RunningX64}
    ${OrIfNot} ${AtLeastWin10}
        MessageBox MB_OK|MB_ICONSTOP "${NAME} needs a 64-bit Windows 11." /SD IDOK
        Quit
    ${EndIf}
    System::Call 'kernel32::IsProcessorFeaturePresent(i 40) i .r0'   ; AVX2
    ${If} $0 = 0
        MessageBox MB_OK|MB_ICONSTOP "This processor is too old: it has no AVX2, which phones need." /SD IDOK
        Quit
    ${EndIf}
FunctionEnd

Section "${NAME}" Main
    SectionIn RO
    !insertmacro closed
    InitPluginsDir
    ${If} ${FileExists} "$INSTDIR\uninstall.exe"                       ; an older version: its own list says what it brought
    CopyFiles /SILENT "$INSTDIR\uninstall.exe" "$PLUGINSDIR\old.exe"
    ExecWait '"$PLUGINSDIR\old.exe" /S /UPDATE _?=$INSTDIR' $0
    ${If} $0 != 0
        Abort "The version that is here could not be removed"
    ${EndIf}
    ${EndIf}
    SetOutPath "$INSTDIR"
    File /r "${FILES}\*"
    WriteUninstaller "$INSTDIR\uninstall.exe"
    CreateShortCut "$SMPROGRAMS\${NAME}.lnk" "$INSTDIR\build\app\vphone.exe" "" "$INSTDIR\app\vphone.ico" 0 SW_SHOWNORMAL "" "Runs iPhones on this PC, and your apps on them"
    WriteRegStr HKCU "${KEY}" "DisplayName" "${NAME}"
    WriteRegStr HKCU "${KEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\app\vphone.ico"
    WriteRegStr HKCU "${KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteRegStr HKCU "${KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
    WriteRegDWORD HKCU "${KEY}" "EstimatedSize" ${SIZE}
    WriteRegDWORD HKCU "${KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${KEY}" "NoRepair" 1
SectionEnd
Section "The command ios in terminals" Command
    !insertmacro ask path $0
    Pop $1
SectionEnd
Section /o "An icon on the desktop" Desktop
    CreateShortCut "$DESKTOP\${NAME}.lnk" "$INSTDIR\build\app\vphone.exe" "" "$INSTDIR\app\vphone.ico"
SectionEnd
Section "-Icons"
    System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'     ; Windows keeps pictures of icons by their path, and would go on showing the ones of the version before
SectionEnd

Section "Uninstall"
    !insertmacro closed
    ${GetParameters} $R0
    ClearErrors
    ${GetOptions} $R0 "/UPDATE" $R1
    ${If} ${Errors}                                                    ; not for an update: that keeps shortcuts, command and phones
        !insertmacro ask data $0
        Pop $1
        ${If} $1 != ""
            MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "Delete your phones, with all apps and data in them, and the iOS versions too? This cannot be undone.$\r$\n$\r$\nThey are in $1" /SD IDNO IDNO keep
            DetailPrint "Deleting phones and iOS versions"
            !insertmacro ask clear $0
            Pop $1
          keep:
        ${EndIf}
        !insertmacro ask nopath $0
        Pop $1
        Delete "$SMPROGRAMS\${NAME}.lnk"
        Delete "$DESKTOP\${NAME}.lnk"
        DeleteRegKey HKCU "${KEY}"
    ${EndIf}
    !include "${REMOVE}"
    RMDir /r "$INSTDIR\python\__pycache__"                             ; what Python left beside the program's files
    RMDir /r "$INSTDIR\firmware\__pycache__"
    RMDir /r "$INSTDIR\tools\__pycache__"
    RMDir /r "$INSTDIR\tools\windows\__pycache__"
    RMDir "$INSTDIR\firmware"
    RMDir "$INSTDIR\tools\windows"
    RMDir "$INSTDIR\tools"
    RMDir "$INSTDIR\python"
    Delete "$INSTDIR\uninstall.exe"
    SetOutPath "$TEMP"
    RMDir "$INSTDIR"
SectionEnd
