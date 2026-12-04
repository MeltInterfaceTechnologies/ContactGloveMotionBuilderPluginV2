Unicode true
!include "MUI2.nsh"
!include "Sections.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"

!define APP "ContactGloveMotionBuilderV2"
!define TITLE "ContactGlove MotionBuilder Plugin v2"
!define PUBLISHER "Melt Interface Technologies Inc."
!define ARP "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APP}"
!ifndef APP_VERSION
  !define APP_VERSION "0.0.0"
!endif
!ifndef DIST_DIR
  !define DIST_DIR "..\dist"
!endif
!ifndef OUTPUT_DIR
  !define OUTPUT_DIR "..\dist\installer"
!endif

Name "${TITLE}"
OutFile "${OUTPUT_DIR}\${APP}_Installer_${APP_VERSION}.exe"
InstallDir "$PROGRAMFILES64\Melt Interface Technologies\${APP}"
RequestExecutionLevel admin
SetCompressor zlib
SetOverwrite on
VIProductVersion "${APP_VERSION}.0"
VIAddVersionKey /LANG=1033 "ProductName" "${TITLE}"
VIAddVersionKey /LANG=1033 "LegalCopyright" "Copyright (c) 2026 ${PUBLISHER}"
VIAddVersionKey /LANG=1033 "CompanyName" "${PUBLISHER}"
VIAddVersionKey /LANG=1033 "FileDescription" "${TITLE} Installer"
VIAddVersionKey /LANG=1033 "FileVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=1033 "ProductVersion" "${APP_VERSION}"

!ifdef RELEASE_SIGNING
  ; The signing context is provided only by the local release process.
  !uninstfinalize 'pwsh.exe -NoLogo -NoProfile -NonInteractive -File "$%CGMB_NSIS_SIGN_HOOK%" "%1"' = 0
!endif

!define MUI_ICON "..\plugin\resources\ContactGloveIcon.ico"
!define MUI_UNICON "..\plugin\resources\ContactGloveIcon.ico"
!insertmacro MUI_PAGE_WELCOME
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE VerifySelection
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Japanese"

LangString NoHost ${LANG_ENGLISH} "No supported MotionBuilder installation was found (2024–2027)."
LangString NoHost ${LANG_JAPANESE} "対応するMotionBuilder（2024～2027）が見つかりませんでした。"
LangString NoSelection ${LANG_ENGLISH} "Select at least one MotionBuilder version."
LangString NoSelection ${LANG_JAPANESE} "MotionBuilderのバージョンを1つ以上選択してください。"
LangString MovedHost ${LANG_ENGLISH} "The MotionBuilder installation path changed. Uninstall this plugin before reinstalling it."
LangString MovedHost ${LANG_JAPANESE} "MotionBuilderのインストール先が変わりました。このプラグインをアンインストールしてから、再インストールしてください。"
LangString WriteFailed ${LANG_ENGLISH} "Installation could not write all files. Close MotionBuilder and retry."
LangString WriteFailed ${LANG_JAPANESE} "すべてのファイルを書き込めませんでした。MotionBuilderを終了してから、もう一度お試しください。"
LangString DeleteFailed ${LANG_ENGLISH} "Some plugin files could not be removed. Close MotionBuilder and retry."
LangString DeleteFailed ${LANG_JAPANESE} "一部のプラグインファイルを削除できませんでした。MotionBuilderを終了してから、もう一度お試しください。"

Var Host2024
Var Host2025
Var Host2026
Var Host2027
Var SelectedCount
Var RemoveFailed

; A shared exact file list keeps the installer and uninstaller in sync.
!macro PayloadFiles mode year
  !insertmacro PayloadFile ${mode} ${year} "" "${APP}.dll"
  !insertmacro PayloadFile ${mode} ${year} "${APP}" "ContactGloveIcon.png"
  !insertmacro PayloadNoticeFiles ${mode} ${year} "${APP}\licenses"
  !insertmacro PayloadNoticeFiles ${mode} ${year} "${APP}\licenses\ContactGloveSDKv2"
!macroend

!macro PayloadNoticeFiles mode year dir
  !insertmacro PayloadFile ${mode} ${year} "${dir}" "LICENSE.md"
  !insertmacro PayloadFile ${mode} ${year} "${dir}" "NOTICE.md"
  !insertmacro PayloadFile ${mode} ${year} "${dir}" "THIRD_PARTY_NOTICES.md"
!macroend

!macro PayloadFile mode year dir file
  !if "${mode}" == "install"
    !if "${dir}" == ""
      SetOutPath "$Host${year}\bin\x64\plugins"
      File "${DIST_DIR}\${year}\${file}"
    !else
      SetOutPath "$Host${year}\bin\x64\plugins\${dir}"
      File "${DIST_DIR}\${year}\${dir}\${file}"
    !endif
  !else
    !if "${dir}" == ""
      IfFileExists "$0\bin\x64\plugins\${file}" 0 +2
        Delete "$0\bin\x64\plugins\${file}"
    !else
      IfFileExists "$0\bin\x64\plugins\${dir}\${file}" 0 +2
        Delete "$0\bin\x64\plugins\${dir}\${file}"
    !endif
  !endif
!macroend

!macro Fail message code
  IfSilent +2
    MessageBox MB_OK|MB_ICONSTOP "$(${message})"
  SetErrorLevel ${code}
  Abort
!macroend

; Register recovery before writing payloads so a partial install can be removed.
Section "-Register uninstaller"
  StrCpy $INSTDIR "$PROGRAMFILES64\Melt Interface Technologies\${APP}"
  ClearErrors
  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKLM "${ARP}" "DisplayName" "${TITLE}"
  WriteRegStr HKLM "${ARP}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKLM "${ARP}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKLM "${ARP}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${ARP}" "InstallerLanguage" "$LANGUAGE"
  WriteRegDWORD HKLM "${ARP}" "NoModify" 1
  WriteRegDWORD HKLM "${ARP}" "NoRepair" 1
  ${If} ${Errors}
    !insertmacro Fail WriteFailed 2
  ${EndIf}
SectionEnd

!macro InstallYear year
Section "MotionBuilder ${year}" Sec${year}
  ClearErrors
  WriteRegStr HKLM "${ARP}" "MotionBuilder${year}" "$Host${year}"
  ${If} ${Errors}
    !insertmacro Fail WriteFailed 2
  ${EndIf}
  !insertmacro PayloadFiles install ${year}
  ${If} ${Errors}
    !insertmacro Fail WriteFailed 2
  ${EndIf}
SectionEnd
!macroend

!insertmacro InstallYear 2024
!insertmacro InstallYear 2025
!insertmacro InstallYear 2026
!insertmacro InstallYear 2027

LangString Desc2024 ${LANG_ENGLISH} "Installs the ContactGlove plugin for MotionBuilder 2024."
LangString Desc2024 ${LANG_JAPANESE} "MotionBuilder 2024用のContactGloveプラグインをインストールします。"
LangString Desc2025 ${LANG_ENGLISH} "Installs the ContactGlove plugin for MotionBuilder 2025."
LangString Desc2025 ${LANG_JAPANESE} "MotionBuilder 2025用のContactGloveプラグインをインストールします。"
LangString Desc2026 ${LANG_ENGLISH} "Installs the ContactGlove plugin for MotionBuilder 2026."
LangString Desc2026 ${LANG_JAPANESE} "MotionBuilder 2026用のContactGloveプラグインをインストールします。"
LangString Desc2027 ${LANG_ENGLISH} "Installs the ContactGlove plugin for MotionBuilder 2027."
LangString Desc2027 ${LANG_JAPANESE} "MotionBuilder 2027用のContactGloveプラグインをインストールします。"

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${Sec2024} $(Desc2024)
  !insertmacro MUI_DESCRIPTION_TEXT ${Sec2025} $(Desc2025)
  !insertmacro MUI_DESCRIPTION_TEXT ${Sec2026} $(Desc2026)
  !insertmacro MUI_DESCRIPTION_TEXT ${Sec2027} $(Desc2027)
!insertmacro MUI_FUNCTION_DESCRIPTION_END


!macro DetectYear year
  ReadRegStr $Host${year} HKLM "Software\Autodesk\MotionBuilder\${year}" "InstallPath"
  ${If} $Host${year} == ""
    StrCpy $Host${year} "$PROGRAMFILES64\Autodesk\MotionBuilder ${year}"
  ${EndIf}
  GetFullPathName $Host${year} "$Host${year}"
  ${IfNot} ${FileExists} "$Host${year}\bin\x64\motionbuilder.exe"
    StrCpy $Host${year} ""
    SectionSetFlags ${Sec${year}} 0
    SectionSetText ${Sec${year}} ""
  ${Else}
    ReadRegStr $0 HKLM "${ARP}" "MotionBuilder${year}"
    ${If} $0 != ""
    ${AndIf} $0 != $Host${year}
      !insertmacro Fail MovedHost 2
    ${EndIf}
    IntOp $SelectedCount $SelectedCount + 1
  ${EndIf}
!macroend

Function .onInit
  ${IfNot} ${RunningX64}
    SetErrorLevel 2
    Abort
  ${EndIf}
  SetRegView 64
  !insertmacro MUI_LANGDLL_DISPLAY
  StrCpy $SelectedCount 0
  !insertmacro DetectYear 2024
  !insertmacro DetectYear 2025
  !insertmacro DetectYear 2026
  !insertmacro DetectYear 2027
  ${If} $SelectedCount == 0
    !insertmacro Fail NoHost 2
  ${EndIf}
FunctionEnd

!macro CountYear year
  ${If} ${SectionIsSelected} ${Sec${year}}
    IntOp $SelectedCount $SelectedCount + 1
  ${EndIf}
!macroend

Function VerifySelection
  StrCpy $SelectedCount 0
  !insertmacro CountYear 2024
  !insertmacro CountYear 2025
  !insertmacro CountYear 2026
  !insertmacro CountYear 2027
  ${If} $SelectedCount == 0
    MessageBox MB_OK|MB_ICONEXCLAMATION "$(NoSelection)"
    Abort
  ${EndIf}
FunctionEnd

!macro RemoveYear year
  ReadRegStr $0 HKLM "${ARP}" "MotionBuilder${year}"
  ${If} $0 != ""
    ClearErrors
    !insertmacro PayloadFiles uninstall ${year}
    ${If} ${Errors}
      StrCpy $RemoveFailed 1
    ${Else}
      ; No recursive removal: other plugins or user files may coexist.
      RMDir "$0\bin\x64\plugins\${APP}\licenses\ContactGloveSDKv2"
      RMDir "$0\bin\x64\plugins\${APP}\licenses"
      RMDir "$0\bin\x64\plugins\${APP}"
      DeleteRegValue HKLM "${ARP}" "MotionBuilder${year}"
    ${EndIf}
  ${EndIf}
!macroend

Function un.onInit
  SetRegView 64
  ReadRegStr $0 HKLM "${ARP}" "InstallerLanguage"
  ${If} $0 != ""
    StrCpy $LANGUAGE $0
  ${EndIf}
FunctionEnd

Section "Uninstall"
  StrCpy $RemoveFailed 0
  !insertmacro RemoveYear 2024
  !insertmacro RemoveYear 2025
  !insertmacro RemoveYear 2026
  !insertmacro RemoveYear 2027
  ${If} $RemoveFailed == 1
    !insertmacro Fail DeleteFailed 2
  ${EndIf}
  DeleteRegKey HKLM "${ARP}"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
