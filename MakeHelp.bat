@echo off
REM -- First make map file from Microsoft Visual C++ generated resource.h
echo // MAKEHELP.BAT generated Help Map file.  Used by THE_CONNECTOR_CHAT.HPJ. >"hlp\the_connector_chat.hm"
echo. >>"hlp\the_connector_chat.hm"
echo // Commands (ID_* and IDM_*) >>"hlp\the_connector_chat.hm"
makehm ID_,HID_,0x10000 IDM_,HIDM_,0x10000 resource.h >>"hlp\the_connector_chat.hm"
echo. >>"hlp\the_connector_chat.hm"
echo // Prompts (IDP_*) >>"hlp\the_connector_chat.hm"
makehm IDP_,HIDP_,0x30000 resource.h >>"hlp\the_connector_chat.hm"
echo. >>"hlp\the_connector_chat.hm"
echo // Resources (IDR_*) >>"hlp\the_connector_chat.hm"
makehm IDR_,HIDR_,0x20000 resource.h >>"hlp\the_connector_chat.hm"
echo. >>"hlp\the_connector_chat.hm"
echo // Dialogs (IDD_*) >>"hlp\the_connector_chat.hm"
makehm IDD_,HIDD_,0x20000 resource.h >>"hlp\the_connector_chat.hm"
echo. >>"hlp\the_connector_chat.hm"
echo // Frame Controls (IDW_*) >>"hlp\the_connector_chat.hm"
makehm IDW_,HIDW_,0x50000 resource.h >>"hlp\the_connector_chat.hm"
REM -- Make help for Project THE_CONNECTOR_CHAT


echo Building Win32 Help files
start /wait hcw /C /E /M "hlp\the_connector_chat.hpj"
if errorlevel 1 goto :Error
if not exist "hlp\the_connector_chat.hlp" goto :Error
if not exist "hlp\the_connector_chat.cnt" goto :Error
echo.
if exist Debug\nul copy "hlp\the_connector_chat.hlp" Debug
if exist Debug\nul copy "hlp\the_connector_chat.cnt" Debug
if exist Release\nul copy "hlp\the_connector_chat.hlp" Release
if exist Release\nul copy "hlp\the_connector_chat.cnt" Release
echo.
goto :done

:Error
echo hlp\the_connector_chat.hpj(1) : error: Problem encountered creating help file

:done
echo.
