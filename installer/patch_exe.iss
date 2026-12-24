; Makes ExigoHD.exe from the player's Exigo.exe. Used by AoX_HD.iss and tests\test_installer.iss.
; The includer defines Patches: the folder with exe_patches.iss and exe_patches.bin (tools\mkexe.py, installer_patches).

[Files]
Source: "{#Patches}\exe_patches.bin"; Flags: dontcopy

[CustomMessages]
ru.WrongExe=Эта версия Exigo.exe не поддерживается.%n%nМод ставится на: %1.
en.WrongExe=This version of Exigo.exe is not supported.%n%nThe mod works with: %1.
ru.PatchFailed=Не удалось создать ExigoHD.exe из Exigo.exe. Файлы игры не изменены.%n%n%1
en.PatchFailed=Could not make ExigoHD.exe from Exigo.exe. The game files were not changed.%n%n%1

[Code]
{ the next Count bytes of Data go to Offset; stream to stream, so that no text conversion touches them }
procedure PatchBlock(Exe, Data: TStream; Offset, Count: Integer);
begin
  Exe.Seek(Offset, 0);
  Exe.CopyFrom(Data, Count, $100000);
end;

#include AddBackslash(Patches) + "exe_patches.iss"

{ Src is only read. Returns the error text, empty on success. }
function MakePatchedExe(Src, Dst: String): String;
var
  Id, Sha1: String;
  Source, Exe, Data: TFileStream;
begin
  Result := '';
  try
    Id := GameIdBySha1(GetSHA1OfFile(Src));
    if Id = '' then
    begin
      Result := FmtMessage(CustomMessage('WrongExe'), [SupportedGames]);
      Exit;
    end;
    ExtractTemporaryFile('exe_patches.bin');
    Exe := TFileStream.Create(Dst, fmCreate);
    try
      Source := TFileStream.Create(Src, fmOpenRead or fmShareDenyWrite);
      try
        Exe.CopyFrom(Source, Source.Size, $100000);
      finally
        Source.Free;
      end;
      Data := TFileStream.Create(ExpandConstant('{tmp}\exe_patches.bin'), fmOpenRead or fmShareDenyWrite);
      try
        ApplyPatches(Id, Exe, Data);
      finally
        Data.Free;
      end;
    finally
      Exe.Free;
    end;
    Sha1 := GetSHA1OfFile(Dst);
    if Sha1 <> PatchedSha1(Id) then
      Result := FmtMessage(CustomMessage('PatchFailed'), ['SHA-1: ' + Sha1]);
  except
    Result := FmtMessage(CustomMessage('PatchFailed'), [GetExceptionMessage]);
  end;
end;
