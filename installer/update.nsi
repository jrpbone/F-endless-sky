; A small update: it only holds the files that changed, and needs the game to be on the computer already.
; Called by make_update.sh with VERSION, OUT, LIST, ICON and two BASE_SIZEs.
Unicode true
!include "MUI2.nsh"
!include "FileFunc.nsh"
!define KEY "Software\John Ralph P. Bone\Endless Sky Boarding Battles"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Endless Sky Boarding Battles"
Name "Endless Sky Boarding Battles update ${VERSION}"
OutFile "${OUT}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
ShowInstDetails nevershow
Var OLD
!define MUI_ICON "${ICON}"
!define MUI_FINISHPAGE_TITLE "Update finished"
!define MUI_FINISHPAGE_TEXT "You now have version ${VERSION}. Your pilots, settings and plugins are untouched."
!define MUI_FINISHPAGE_RUN "$INSTDIR\Endless Sky.exe"
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_LANGUAGE "English"

; Look in one part of the registry.
!macro Look ROOT VIEW
	StrCmp $INSTDIR "" 0 +7
	SetRegView ${VIEW}
	ReadRegStr $0 ${ROOT} "${KEY}" ""
	StrCmp $0 "" +4
	IfFileExists "$0\Endless Sky.exe" 0 +3
	StrCpy $INSTDIR $0
	StrCpy $1 ${VIEW}
!macroend

Function .onInit
	StrCpy $INSTDIR ""
	!insertmacro Look HKLM 32
	!insertmacro Look HKLM 64
	!insertmacro Look HKCU 32
	!insertmacro Look HKCU 64
	StrCmp $INSTDIR "" 0 there
	StrCpy $0 "$PROGRAMFILES64\Endless Sky Boarding Battles"
	IfFileExists "$0\Endless Sky.exe" 0 +2
	StrCpy $INSTDIR $0
	StrCmp $INSTDIR "" 0 there
	MessageBox MB_ICONINFORMATION|MB_OK "The game is not on this computer yet. Please run EndlessSky-BoardingBattles-Setup first. After that, this small update is enough."
	Abort
there:
	; Every version from the first one with a number can take this update.
	IfFileExists "$INSTDIR\version.txt" good
	StrCpy $OLD 0
	ClearErrors
	FileOpen $2 "$INSTDIR\battle\game.js" r
	IfErrors old
	FileSeek $2 0 END $OLD
	FileClose $2
	IntCmp $OLD ${BASE_SIZE} good
	; Git on Windows may have changed the ends of the lines.
	IntCmp $OLD ${BASE_SIZE_CRLF} good
old:
	MessageBox MB_ICONINFORMATION|MB_OK "The game on this computer is older than this update can handle. Please run EndlessSky-BoardingBattles-Setup once. Your pilots stay."
	Abort
good:
	; Windows cannot replace a program that is running.
	ClearErrors
	FileOpen $2 "$INSTDIR\Endless Sky.exe" a
	IfErrors 0 free
	MessageBox MB_ICONEXCLAMATION|MB_RETRYCANCEL "Please close the game first." IDRETRY good
	Abort
free:
	FileClose $2
FunctionEnd

Section
	!include "${LIST}"
	WriteRegStr HKLM "${UNKEY}" "DisplayVersion" "${VERSION}"
SectionEnd
