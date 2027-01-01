# One installer for everything: if the game is there already, it updates it in its own folder without asking anything
# again. If not, it installs it. This changes a copy of CMake's own installer script.
file(READ "${CMAKE_ROOT}/Modules/Internal/CPack/NSIS.template.in" SETUP)

function(change_setup OLD NEW)
	string(FIND "${SETUP}" "${OLD}" PLACE)
	if(PLACE EQUAL -1)
		message(FATAL_ERROR "The installer script of this CMake has no \"${OLD}\"")
	endif()
	string(REPLACE "${OLD}" "${NEW}" CHANGED "${SETUP}")
	set(SETUP "${CHANGED}" PARENT_SCOPE)
endfunction()

change_setup([=[  !include Sections.nsh]=] [=[  !include Sections.nsh

Var IS_UPDATE
Var OLD_VERSION
Var WELCOME_TITLE
Var WELCOME_TEXT
Var FINISH_TITLE
Var FINISH_TEXT

; An update keeps the folder and the start menu, so these pages do not show up.
Function SkipIfUpdate
  StrCmp $IS_UPDATE "1" 0 +2
    Abort
FunctionEnd
]=])

change_setup([=[  !insertmacro MUI_PAGE_WELCOME]=] [=[  !define MUI_WELCOMEPAGE_TITLE "$WELCOME_TITLE"
  !define MUI_WELCOMEPAGE_TEXT "$WELCOME_TEXT"
  !insertmacro MUI_PAGE_WELCOME]=])

change_setup([=[  @CPACK_NSIS_LICENSE_PAGE@]=] [=[  !define MUI_PAGE_CUSTOMFUNCTION_PRE SkipIfUpdate
  @CPACK_NSIS_LICENSE_PAGE@]=])

change_setup([=[  !insertmacro MUI_PAGE_DIRECTORY]=] [=[  !define MUI_PAGE_CUSTOMFUNCTION_PRE SkipIfUpdate
  !insertmacro MUI_PAGE_DIRECTORY]=])

change_setup([=[  !insertmacro MUI_PAGE_STARTMENU Application]=] [=[  !define MUI_PAGE_CUSTOMFUNCTION_PRE SkipIfUpdate
  !insertmacro MUI_PAGE_STARTMENU Application]=])

change_setup([=[  !insertmacro MUI_PAGE_FINISH]=] [=[  !define MUI_FINISHPAGE_TITLE "$FINISH_TITLE"
  !define MUI_FINISHPAGE_TEXT "$FINISH_TEXT"
  !insertmacro MUI_PAGE_FINISH]=])

change_setup([=[  noOptionsPage:
]=] [=[  noOptionsPage:

  ; These pages want \r\n as plain text for a new line.
  StrCpy $IS_UPDATE "0"
  StrCpy $WELCOME_TITLE "Install @CPACK_NSIS_PACKAGE_NAME@"
  StrCpy $WELCOME_TEXT "This installs version @CPACK_PACKAGE_VERSION@ of the game on your computer.\r\n\r\nThe original Endless Sky and its pilots stay as they are.\r\n\r\nClick Next to continue."
  StrCpy $FINISH_TITLE "The game is installed"
  StrCpy $FINISH_TEXT "You have version @CPACK_PACKAGE_VERSION@.\r\n\r\nFor a newer version, just run the newer Setup. It updates the game and keeps your pilots."

  ; Is it here already? Look where the last Setup put it, and then in the usual folder.
  ReadRegStr $0 SHCTX "Software\@CPACK_PACKAGE_VENDOR@\@CPACK_PACKAGE_INSTALL_REGISTRY_KEY@" ""
  StrCmp $0 "" 0 +2
  ; Until 0.11.5.77 the publisher had another name.
  ReadRegStr $0 SHCTX "Software\John Ralph P. Bone\@CPACK_PACKAGE_INSTALL_REGISTRY_KEY@" ""
  StrCmp $0 "" usualFolder
  IfFileExists "$0\Endless Sky.exe" 0 usualFolder
  StrCpy $INSTDIR $0
  Goto isUpdate
usualFolder:
  IfFileExists "$INSTDIR\Endless Sky.exe" 0 setupReady
isUpdate:
  StrCpy $IS_UPDATE "1"
  StrCpy $OLD_VERSION "an older version"
  ClearErrors
  FileOpen $1 "$INSTDIR\version.txt" r
  IfErrors noVersion
  FileRead $1 $OLD_VERSION 40
  FileClose $1
trimVersion:
  StrCpy $2 $OLD_VERSION 1 -1
  StrCmp $2 "$\n" +2
  StrCmp $2 "$\r" 0 +3
  StrCpy $OLD_VERSION $OLD_VERSION -1
  Goto trimVersion
  StrCpy $OLD_VERSION "version $OLD_VERSION"
noVersion:
  StrCpy $WELCOME_TITLE "Update @CPACK_NSIS_PACKAGE_NAME@"
  StrCpy $WELCOME_TEXT "The game is already on this computer, so this updates it.\r\n\r\nYou have $OLD_VERSION. The new one is version @CPACK_PACKAGE_VERSION@.\r\n\r\nYour pilots, settings and plugins stay. Click Next to update."
  StrCpy $FINISH_TITLE "The game is updated"
  StrCpy $FINISH_TEXT "You now have version @CPACK_PACKAGE_VERSION@. Your pilots, settings and plugins are still there."

  ; Windows cannot replace a program that is running.
isRunning:
  ClearErrors
  FileOpen $1 "$INSTDIR\Endless Sky.exe" a
  IfErrors 0 notRunning
  MessageBox MB_ICONEXCLAMATION|MB_RETRYCANCEL "Please close the game first." /SD IDCANCEL IDRETRY isRunning
  Abort
notRunning:
  FileClose $1
setupReady:
]=])

file(WRITE "${CMAKE_BINARY_DIR}/one_setup/NSIS.template.in" "${SETUP}")
list(PREPEND CMAKE_MODULE_PATH "${CMAKE_BINARY_DIR}/one_setup")
