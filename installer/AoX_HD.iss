; Armies of Exigo HD - installer for the hi-res mod (ExigoHD.exe + aoxhook.dll + xmlmod\layouts)
; Build: python aox.py installer (passes AppVer and GameDir, only game.ico is taken from there; the payload comes from build\)
; ExigoHD.exe is not in the package: patch_exe.iss makes it from the player's Exigo.exe

#define AppName "Armies of Exigo HD"
#ifndef GameDir
  #error Build with: python aox.py installer
#endif
#ifndef AppVer
  #error Build with: python aox.py installer
#endif
#define Payload "..\build"
#define Patches Payload + "\exe_patches"

[Setup]
AppId={{8D56FDA9-CA75-4B61-9D60-243C0A05E2D0}
AppName={#AppName}
AppVersion={#AppVer}
AppVerName={#AppName} {#AppVer}
DefaultDirName={code:GetGameDir}
DefaultGroupName=Armies of Exigo
AppendDefaultDirName=no
DirExistsWarning=no
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline
OutputDir={#Payload}\installer
OutputBaseFilename=ArmiesOfExigo_HD_Setup_{#AppVer}
SetupIconFile={#GameDir}\game.ico
UninstallDisplayIcon={app}\ExigoHD.exe
UninstallDisplayName={#AppName}
UninstallFilesDir={app}\uninstall_hd
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"; InfoBeforeFile: "readme_ru.txt"
Name: "en"; MessagesFile: "compiler:Default.isl"; InfoBeforeFile: "readme_en.txt"

[CustomMessages]
ru.NoGame=В выбранной папке не найдена игра Armies of Exigo (нет Exigo.exe или libxml2.dll).%n%nУкажите папку, в которую установлена игра.
en.NoGame=Armies of Exigo was not found in the selected folder (Exigo.exe or libxml2.dll is missing).%n%nPlease select the folder the game is installed in.
ru.Shortcut=Armies of Exigo HD
en.Shortcut=Armies of Exigo HD
ru.RunGame=Запустить Armies of Exigo HD
en.RunGame=Launch Armies of Exigo HD

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
; made by PrepareToInstall
Source: "{tmp}\ExigoHD.exe"; DestDir: "{app}"; Flags: external ignoreversion
Source: "{#Payload}\aoxhook.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\xmlmod\layouts\*"; DestDir: "{app}\xmlmod\layouts"; Flags: ignoreversion recursesubdirs createallsubdirs
; the English game: labels of the mod in English
Source: "{#Payload}\layouts_en\*"; DestDir: "{app}\xmlmod\layouts"; Flags: ignoreversion recursesubdirs; Check: IsGame('en14')
; in the language of the installer
Source: "readme_ru.txt"; DestDir: "{app}"; DestName: "AoX_HD_readme.txt"; Languages: ru; Flags: ignoreversion
Source: "readme_en.txt"; DestDir: "{app}"; DestName: "AoX_HD_readme.txt"; Languages: en; Flags: ignoreversion

[InstallDelete]
; the exe was called Exigo_1440.exe in earlier builds
Type: files; Name: "{app}\Exigo_1440.exe"
; layouts of older versions (per-resolution files) and of this one: rebuilt from scratch
Type: filesandordirs; Name: "{app}\xmlmod\files"
Type: filesandordirs; Name: "{app}\xmlmod\layouts"
; debug leftovers of development builds
Type: files; Name: "{app}\xmlmod\*.txt"
Type: files; Name: "{app}\xmlmod\dump.on"
Type: files; Name: "{app}\xmlmod\interp.*"

[Icons]
Name: "{group}\{cm:Shortcut}"; Filename: "{app}\ExigoHD.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\{cm:Shortcut}"; Filename: "{app}\ExigoHD.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\ExigoHD.exe"; WorkingDir: "{app}"; Description: "{cm:RunGame}"; Flags: nowait postinstall skipifsilent unchecked

[UninstallDelete]
Type: files; Name: "{app}\aoxhook.log"
Type: dirifempty; Name: "{app}\xmlmod"

#include "patch_exe.iss"

[Code]
function GetGameDir(Param: String): String;
var
  S: String;
begin
  // the game's own (Inno-based) installer registers its folder here
  if RegQueryStringValue(HKLM32, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Armies of Exigo_is1', 'InstallLocation', S) and (S <> '') then
    Result := RemoveBackslashUnlessRoot(S)
  else if RegQueryStringValue(HKCU, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Armies of Exigo_is1', 'InstallLocation', S) and (S <> '') then
    Result := RemoveBackslashUnlessRoot(S)
  else
    Result := ExpandConstant('{autopf32}\Armies of Exigo');
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Dir: String;
begin
  Result := True;
  if CurPageID = wpSelectDir then
  begin
    Dir := AddBackslash(WizardDirValue);
    if not FileExists(Dir + 'Exigo.exe') or not FileExists(Dir + 'libxml2.dll') then
    begin
      MsgBox(CustomMessage('NoGame'), mbError, MB_OK);
      Result := False;
    end
    else if GameIdBySha1(GetSHA1OfFile(Dir + 'Exigo.exe')) = '' then
    begin
      MsgBox(FmtMessage(CustomMessage('WrongExe'), [SupportedGames]), mbError, MB_OK);
      Result := False;
    end;
  end;
end;

var
  GameId: String;

function IsGame(Id: String): Boolean;
begin
  Result := GameId = Id;
end;

{ before anything in the game folder is touched: an error text stops the installation }
function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  GameId := GameIdBySha1(GetSHA1OfFile(ExpandConstant('{app}\Exigo.exe')));
  Result := MakePatchedExe(ExpandConstant('{app}\Exigo.exe'), ExpandConstant('{tmp}\ExigoHD.exe'));
end;
