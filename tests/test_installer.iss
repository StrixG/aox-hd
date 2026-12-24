; Runs the installer's exe patching without installing anything (aox.py installer):
; test_installer.exe /VERYSILENT /src=<Exigo.exe> /dst=<patched exe> /result=<text file: the error, empty on success>
[Setup]
AppName=AoX HD installer test
AppVersion=1
DefaultDirName={tmp}
PrivilegesRequired=lowest
Uninstallable=no
OutputBaseFilename=test_installer

[Languages]
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

#include "..\installer\patch_exe.iss"

function InitializeSetup: Boolean;
begin
  SaveStringToFile(ExpandConstant('{param:result}'), MakePatchedExe(ExpandConstant('{param:src}'), ExpandConstant('{param:dst}')), False);
  Result := False;
end;
