unit HeadlessRender;

{$mode delphi}

{ Headless CLI rendering for MB3D (FPC-only).
  Usage: Mandelbulb3D.exe --render input.m3p --output result.png [options]
  Forms are created in memory (controls hold valid values from LoadParameter/SetEditsFromHeader)
  but Application.ShowMainForm := False keeps them invisible. The timer-driven pipeline
  (Timer4Timer -> Timer8Timer) runs via Application.Run and HeadlessOnRenderComplete
  saves output + calls Halt(0). }

interface

uses Graphics;

var
  HeadlessMode: Boolean;
  HeadlessCompact8: Boolean;
  HeadlessInputFile: String;
  HeadlessOutputFile: String;
  HeadlessFormat: Integer;    // 0=PNG, 1=JPG, 2=BMP
  HeadlessWidth: Integer;     // 0 = use .m3p value
  HeadlessHeight: Integer;    // 0 = use .m3p value
  HeadlessThreads: Integer;   // 0 = use default

procedure HeadlessParseArgs;
procedure HeadlessStart;
procedure HeadlessOnRenderComplete(bmp: TBitmap);
procedure HeadlessLog(const S: String);
procedure HeadlessMissing(const S: String);

implementation

uses
  Windows, SysUtils, Classes, Forms,
  FileHandling;

{$I-} // The caller may stop reading the output or close it at any time.

var
  Missing: String;

procedure EnsureConsole;
const
  ATTACH_PARENT_PROCESS = DWORD(-1);
begin
  { Try to attach to parent process console (e.g., cmd.exe).
    If that fails (no parent console), allocate a new one. }
  if not AttachConsole(ATTACH_PARENT_PROCESS) then
    AllocConsole;
  { Tell FPC RTL this is now a console app, then reinitialize
    Input/Output/ErrOutput from the new Windows std handles. }
  IsConsole := True;
  SysInitStdIO;
end;

function FormatFromExtension(const FileName: String): Integer;
var Ext: String;
begin
  Ext := LowerCase(ExtractFileExt(FileName));
  if Ext = '.jpg' then Result := 1
  else if Ext = '.jpeg' then Result := 1
  else if Ext = '.bmp' then Result := 2
  else if Ext = '.png' then Result := 0
  else Result := -1;
end;

procedure HeadlessLog(const S: String);
begin
  WriteLn('[MB3D] ' + S);
  InOutRes := 0; // else the next file access reports the failed output
end;

// The light values are built several times per render. Name each item once.
procedure HeadlessMissing(const S: String);
begin
  if not HeadlessMode or (Pos(S + ';', Missing) > 0) then Exit;
  Missing := Missing + S + ';';
  HeadlessLog('Warning: ' + S + ' is missing or cannot be read. The picture is rendered without it.');
end;

function HasHeadlessArgs: Boolean;
var I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if (ParamStr(I) = '--render') or (ParamStr(I) = '--help') or
       (ParamStr(I) = '--compact8') then
    begin
      Result := True;
      Exit;
    end;
end;

procedure HeadlessParseArgs;
var
  I: Integer;
  Arg, Val: String;
  HasRender, HasOutput: Boolean;
begin
  HeadlessMode := False;
  HeadlessCompact8 := False;
  HeadlessInputFile := '';
  HeadlessOutputFile := '';
  HeadlessFormat := -1;  // -1 = auto-detect from extension
  HeadlessWidth := 0;
  HeadlessHeight := 0;
  HeadlessThreads := 0;
  HasRender := False;
  HasOutput := False;

  { Only allocate a console if headless args are present.
    This avoids flashing a console window for normal GUI launches. }
  if HasHeadlessArgs then
    EnsureConsole;

  I := 1;
  while I <= ParamCount do
  begin
    Arg := ParamStr(I);

    if (Arg = '--render') and (I < ParamCount) then
    begin
      Inc(I);
      HeadlessInputFile := ParamStr(I);
      HasRender := True;
    end
    else if Arg = '--compact8' then
    begin
      {$IFDEF CPUI386}
      WriteLn(StdErr, 'Error: --compact8 requires the Win64 program');
      Halt(1);
      {$ELSE}
      HeadlessCompact8 := True;
      {$ENDIF}
    end
    else if (Arg = '--output') and (I < ParamCount) then
    begin
      Inc(I);
      HeadlessOutputFile := ParamStr(I);
      HasOutput := True;
    end
    else if (Arg = '--format') and (I < ParamCount) then
    begin
      Inc(I);
      Val := LowerCase(ParamStr(I));
      if Val = 'png' then HeadlessFormat := 0
      else if Val = 'jpg' then HeadlessFormat := 1
      else if Val = 'jpeg' then HeadlessFormat := 1
      else if Val = 'bmp' then HeadlessFormat := 2
      else begin
        WriteLn(StdErr, 'Error: unknown format "' + ParamStr(I) + '". Use png, jpg, or bmp.');
        Halt(1);
      end;
    end
    else if (Arg = '--width') and (I < ParamCount) then
    begin
      Inc(I);
      HeadlessWidth := StrToIntDef(ParamStr(I), 0);
      if (HeadlessWidth <= 0) or (HeadlessWidth > 30000) then
      begin
        WriteLn(StdErr, 'Error: invalid width "' + ParamStr(I) + '"');
        Halt(1);
      end;
    end
    else if (Arg = '--height') and (I < ParamCount) then
    begin
      Inc(I);
      HeadlessHeight := StrToIntDef(ParamStr(I), 0);
      if (HeadlessHeight <= 0) or (HeadlessHeight > 30000) then
      begin
        WriteLn(StdErr, 'Error: invalid height "' + ParamStr(I) + '"');
        Halt(1);
      end;
    end
    else if (Arg = '--threads') and (I < ParamCount) then
    begin
      Inc(I);
      HeadlessThreads := StrToIntDef(ParamStr(I), 0);
      if HeadlessThreads <= 0 then
      begin
        WriteLn(StdErr, 'Error: invalid thread count "' + ParamStr(I) + '"');
        Halt(1);
      end;
    end
    else if Arg = '--help' then
    begin
      WriteLn('Mandelbulb 3D - Headless Rendering');
      WriteLn('Usage: ' + ExtractFileName(ParamStr(0)) + ' --render input.m3p --output result.png [options]');
      WriteLn('');
      WriteLn('Options:');
      WriteLn('  --render FILE    Input .m3p parameter file (required)');
      {$IFNDEF CPUI386}
      WriteLn('  --compact8       Render an alternating ID 45 .m3p with up to six active slots');
      {$ENDIF}
      WriteLn('  --output FILE    Output image path ending in .png, .jpg, .jpeg or .bmp (required)');
      WriteLn('  --format FMT     Output format: png, jpg, bmp (must match the ending)');
      WriteLn('  --width N        Override image width (1..30000)');
      WriteLn('  --height N       Override image height (1..30000)');
      WriteLn('  --threads N      Number of render threads');
      WriteLn('  --help           Show this help');
      Halt(0);
    end;

    Inc(I);
  end;

  if HeadlessCompact8 and not HasRender then
  begin
    WriteLn(StdErr, 'Error: --compact8 requires --render');
    Halt(1);
  end;

  if not HasRender then
    Exit;  // not headless mode -- normal GUI launch

  if not HasOutput then
  begin
    WriteLn(StdErr, 'Error: --render requires --output');
    Halt(1);
  end;

  if not FileExists(HeadlessInputFile) then
  begin
    WriteLn(StdErr, 'Error: input file not found: ' + HeadlessInputFile);
    Halt(1);
  end;

  // Auto-detect format from extension if not explicitly set
  I := FormatFromExtension(HeadlessOutputFile);
  if HeadlessFormat < 0 then
    HeadlessFormat := I;
  if (I < 0) or (I <> HeadlessFormat) then
  begin
    WriteLn(StdErr, 'Error: the output name must end in .png, .jpg, .jpeg or .bmp and match --format: ' + HeadlessOutputFile);
    Halt(1);
  end;

  if HeadlessCompact8 then
  begin
    if not SameText(ExtractFileExt(HeadlessInputFile), '.m3p')
      or FileExists(HeadlessOutputFile) then
    begin
      WriteLn(StdErr, 'Error: --compact8 needs an .m3p input and a new output file');
      Halt(1);
    end;
  end;

  HeadlessMode := True;
  HeadlessLog('Headless render mode');
  HeadlessLog('  Input:   ' + HeadlessInputFile);
  HeadlessLog('  Output:  ' + HeadlessOutputFile);
  case HeadlessFormat of
    0: HeadlessLog('  Format:  PNG');
    1: HeadlessLog('  Format:  JPG');
    2: HeadlessLog('  Format:  BMP');
  end;
  if HeadlessWidth > 0 then
    HeadlessLog('  Width:   ' + IntToStr(HeadlessWidth));
  if HeadlessHeight > 0 then
    HeadlessLog('  Height:  ' + IntToStr(HeadlessHeight));
  if HeadlessThreads > 0 then
    HeadlessLog('  Threads: ' + IntToStr(HeadlessThreads));
end;

procedure HeadlessStart;
begin
  { HeadlessStart is called from TMand3DForm.LoadStartupParas in Mand.pas.
    The actual load/render logic is in LoadStartupParas because it needs
    access to form-internal members (bUserChange, Edit controls).
    This procedure is kept as a hook point — Mand.pas calls it to
    signal the start, then does the work itself. }
  HeadlessLog('Headless render starting...');
end;

{$IFNDEF CPUI386}
procedure SaveCompactOutput(bmp: Graphics.TBitmap);
var
  H: THandle;
  Output: THandleStream;
begin
  // Another renderer can finish while this one is working. Claim the
  // resolved name at save time and keep that handle through the encoder.
  H := Windows.CreateFileW(PWideChar(UTF8Decode(HeadlessOutputFile)),
    GENERIC_WRITE, 0, nil, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0);
  if H = INVALID_HANDLE_VALUE then RaiseLastOSError;
  try
    Output := THandleStream.Create(H);
    try
      case HeadlessFormat of
        0: SavePNG2FStream(HeadlessOutputFile, bmp, Output);
        1: SaveJPEGfromBMP2FStream(HeadlessOutputFile, bmp, 95, Output);
        2: SaveBMP2FStream(HeadlessOutputFile, bmp, Graphics.pf24bit, Output);
      end;
    finally
      Output.Free;
    end;
  finally
    Windows.CloseHandle(H);
  end;
end;
{$ENDIF}

procedure HeadlessOnRenderComplete(bmp: Graphics.TBitmap);
var OutputDir: String;
begin
  HeadlessLog('Render complete. Saving output...');

  { Ensure output directory exists }
  OutputDir := ExtractFilePath(ExpandFileName(HeadlessOutputFile));
  if (OutputDir <> '') and not DirectoryExists(OutputDir) then
    ForceDirectories(OutputDir);

  { bmp is Image1.Picture.Bitmap, already AA-downscaled by the
    caller (SdoAA in Mand.pas before calling us). Save it. }
  {$IFNDEF CPUI386}
  if HeadlessCompact8 then
  begin
    try
      SaveCompactOutput(bmp);
    except
      on E: Exception do
      begin
        HeadlessLog('Error saving ' + HeadlessOutputFile + ' - ' + E.Message);
        Halt(1);
      end;
    end;
  end
  else
  {$ENDIF}
  case HeadlessFormat of
    0: SavePNG(HeadlessOutputFile, bmp, False);
    1: SaveJPEGfromBMP(HeadlessOutputFile, bmp, 95);
    2: SaveBMP(HeadlessOutputFile, bmp, Graphics.pf24bit);
  end;

  HeadlessLog('Saved: ' + HeadlessOutputFile);
  HeadlessLog('Done.');
  Halt(0);
end;

end.
