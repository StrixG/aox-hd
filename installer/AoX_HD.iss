; Armies of Exigo HD - installer for the hi-res mod (ExigoHD.exe + aoxhook.dll + xmlmod\layouts)
; Build: python aox.py installer (passes AppVer and GameDir, only game.ico is taken from there; the payload comes from build\)

#define AppName "Armies of Exigo HD"
#ifndef GameDir
  #error Build with: python aox.py installer
#endif
#ifndef AppVer
  #error Build with: python aox.py installer
#endif
#define Payload "..\build"
; SHA-1 of the supported Exigo.exe (RU 1.4, StarForce-free) - ExigoHD.exe and aoxhook.dll are built against it
#define BaseExeSha1 "e79a7190b2a65b476b7680c211164cc151f38129"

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
InfoBeforeFile=readme_ru.txt
CloseApplications=yes

[Languages]
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
ru.NoGame=В выбранной папке не найдена игра Armies of Exigo (нет Exigo.exe или libxml2.dll).%n%nУкажите папку, в которую установлена игра.
en.NoGame=Armies of Exigo was not found in the selected folder (Exigo.exe or libxml2.dll is missing).%n%nPlease select the folder the game is installed in.
ru.WrongExe=Exigo.exe в этой папке отличается от поддерживаемой версии (русская 1.4 без StarForce).%n%nМод может не работать или вызывать вылеты. Всё равно продолжить?
en.WrongExe=Exigo.exe in this folder differs from the supported version (Russian 1.4, StarForce-free).%n%nThe mod may not work or may crash the game. Continue anyway?
ru.Shortcut=Armies of Exigo HD
en.Shortcut=Armies of Exigo HD
ru.RunGame=Запустить Armies of Exigo HD
en.RunGame=Launch Armies of Exigo HD

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#Payload}\ExigoHD.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\aoxhook.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\xmlmod\layouts\*"; DestDir: "{app}\xmlmod\layouts"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "readme_ru.txt";             DestDir: "{app}"; DestName: "AoX_HD_readme.txt"; Flags: ignoreversion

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
    else if GetSHA1OfFile(Dir + 'Exigo.exe') <> '{#BaseExeSha1}' then
      Result := MsgBox(CustomMessage('WrongExe'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
  end;
end;
