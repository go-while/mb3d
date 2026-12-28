program file_checks;

{$mode delphi}
{$apptype console}

uses Classes, SysUtils, TypeDefinitions, MandHeaderIO, MandFileIO, MandTextIO;

type
  TShortStream = class(TMemoryStream)
    Limit: Integer;
    function Write(const Buffer; Count: LongInt): LongInt; override;
  end;

function TShortStream.Write(const Buffer; Count: LongInt): LongInt;
begin
  if Position + Count > Limit then Count := Limit - Position;
  if Count <= 0 then Exit(0);
  Result := inherited Write(Buffer, Count);
end;

procedure Check(OK: Boolean; const What: string);
begin
  if OK then Exit;
  WriteLn('FAIL ', What);
  Halt(1);
end;

procedure CheckCorpus;
var
  Info: TSearchRec;
  Source, Dest: TMemoryStream;
  Disk, Encoded: TDiskMandHeader10;
  Addon: THeaderCustomAddon;
  Header: TMandHeader10;
  Count, Rejected: Integer;
begin
  Count := 0;
  Rejected := 0;
  Header := Default(TMandHeader10);
  Source := TMemoryStream.Create;
  Dest := TMemoryStream.Create;
  try
    Check(FindFirst('M3Parameter\*.m3p', faAnyFile, Info) = 0, 'run from repository root');
    try
      repeat
        Source.LoadFromFile('M3Parameter\' + Info.Name);
        if SameText(Info.Name, 'Test8.m3p') then
        begin
          Disk.MandId := -1;
          Addon.bHCAversion := 0;
          Check((Source.Size = 2360) and (PLongInt(Source.Memory)^ = 45), 'eight-slot fixture');
          Check(not ReadMandScene(Source, mfParameters, Disk, Addon), 'reject eight slots');
          Check((Disk.MandId = -1) and (Addon.bHCAversion = 0), 'eight-slot failure is atomic');
          Inc(Rejected);
          Continue;
        end;
        Check(ReadMandScene(Source, mfParameters, Disk, Addon), Info.Name);
        Check(TryDecodeMandHeader(Disk, Header), 'decode ' + Info.Name);
        Check(TryEncodeMandHeader(Header, Disk.AuthorBytes, Encoded), 'encode ' + Info.Name);
        Dest.Clear;
        WriteMandParams(Dest, Encoded, Addon);
        Check((Source.Size = Dest.Size) and CompareMem(Source.Memory, Dest.Memory, Dest.Size),
          'round trip ' + Info.Name);
        Inc(Count);
      until FindNext(Info) <> 0;
    finally
      FindClose(Info);
    end;
  finally
    Dest.Free;
    Source.Free;
  end;
  Check((Count >= 79) and (Rejected = 1), 'missing corpus cases');
  WriteLn(Count, ' identical parameter files, ', Rejected, ' unsupported ID 45 rejected');
end;

procedure CheckOffsets;
var
  D: TDiskMandHeader10;
  L: TMandLayout;
begin
  D := Default(TDiskMandHeader10);
  D.MandId := 44;
  D.Width := 12000;
  D.Height := 10000;
  Check(MandLayout(D, mfImage, L), 'large image');
  Check((L.AddonOffset = 2160000840) and (L.RequiredSize = 2160001976) and
    (L.ColorOffset + 4 * L.PixelCount = 2640001976), 'large offsets');
  Check(MandLayout(D, mfMonteCarlo, L) and (L.AddonOffset = 840) and
    (L.PixelOffset = 1976) and (L.RequiredSize = 2160001976), 'Monte Carlo layout');
  D.TilingOptions := 3 or (4 shl 7) or (2 shl 28);
  Check(MandLayout(D, mfImage, L) and (L.Width = 4004) and (L.Height = 2504),
    'tile with crop');
  D.TilingOptions := 1;
  Check(not MandLayout(D, mfImage, L), 'zero tile divisor');
  D.Width := 32767;
  D.Height := 8;
  Check(MandLayout(D, mfMonteCarlo, L) and (L.PixelCount = 32767 * 8),
    'wide Monte Carlo image with noise');
  D.Width := 32768;
  Check(not MandLayout(D, mfMonteCarlo, L), 'Monte Carlo dimension limit');
  D.Width := 12000;
  D.TilingOptions := 0;
  D.Height := High(Integer);
  Check(not MandLayout(D, mfImage, L), 'excessive height');
  D.Height := -1;
  Check(not MandLayout(D, mfParameters, L), 'negative height');
end;

procedure CheckText;
var
  Disk: TDiskMandHeader10;
  Addon: THeaderCustomAddon;
  Parsed: TMandText;
  Lines: TStringList;
  S: AnsiString;
  Slots, P: Integer;
begin
  Disk := Default(TDiskMandHeader10);
  Disk.MandId := 44;
  Disk.Width := 256;
  Disk.Height := 192;
  Disk.AuthorBytes[1][13] := $95;
  Disk.sDOFZsharp2 := 3.125;
  Addon := Default(THeaderCustomAddon);
  Addon.bHCAversion := MandAddonVersion;
  for Slots := 0 to 6 do
  begin
    if Slots > 0 then
    begin
      Addon.Formulas[Slots - 1].iItCount := 1;
      Addon.Formulas[Slots - 1].dOptionValue[15] := Slots + 0.125;
    end;
    S := EncodeMandText(Disk, Addon, 'Test scene');
    Check(TryReadMandText(S, Parsed), 'decode text');
    Check((Parsed.Title = 'Test scene') and (Parsed.Addon.iFCount = Slots) and
      CompareMem(@Disk, @Parsed.Disk, SizeOf(Disk)), 'text header and count');
    Check((Addon.iFCount = 0) and CompareMem(@Addon.Formulas, @Parsed.Addon.Formulas,
      Slots * SizeOf(THAformula)), 'text fields and last byte');
    P := Pos('}', S);
    Delete(S, P - 4, 4);
    Check(not TryReadMandText(S, Parsed) and (Parsed.Title = 'Test scene'),
      'missing final group');
  end;
  Disk.TilingOptions := 1;
  Check(not TryReadMandText(EncodeMandText(Disk, Addon, ''), Parsed),
    'clipboard with zero tile divisor');
  S := 'Mandelbulb3Dv14{6' + StringOfChar('.', 935) + '.2..}';
  Check(TryReadMandText(S, Parsed) and Parsed.Legacy and not Parsed.HasAddon and
    (Parsed.Old.Params[0] = 8) and (PByte(@Parsed.Old)[703] = 1), '704 byte legacy text');
  Lines := TStringList.Create;
  try
    Lines.LoadFromFile('CHANGELOG.txt');
    S := Lines.Text;
    P := Pos('Mandelbulb3Dv16{', S);
    Check((P > 0) and TryReadMandText(Copy(S, P, 4096), Parsed) and
      (Parsed.Disk.MandId = 24) and (Parsed.Addon.iFCount = 2), 'published v16 text');
  finally
    Lines.Free;
  end;
end;

procedure CheckLegacy;
var
  Old: TDiskMandHeader9;
  Runtime: TMandHeader8;
  Header: TMandHeader10;
  Addon: THeaderCustomAddonOld;
  Converted: THeaderCustomAddon;
  Stream: TMemoryStream;
begin
  Old := Default(TDiskMandHeader9);
  Old.Params[0] := 18;
  FillChar(Old.Unused, SizeOf(Old.Unused), 255);
  Old.Extra[410] := 123;
  Old.Light.TBpos[1] := -328;
  Runtime := Default(TMandHeader8);
  Runtime.PCFAddon := @Converted;
  DecodeLegacyHeader(Old, Runtime);
  Check((Runtime.MandId = 18) and (Runtime.PCFAddon = @Converted) and
    (Runtime.PCustomF = nil) and (Runtime.Light.TBpos[1] = -328), 'legacy decode');
  Header := Default(TMandHeader10);
  Header.PCFAddon := @Converted;
  CopyLegacyParams(Runtime, Header);
  Check((Header.PCFAddon = @Converted) and (PByte(@Header.sDOFZsharp2)^ = 123) and
    (Header.sDEcombS = 0), 'legacy scalar upgrade');
  Addon := Default(THeaderCustomAddonOld);
  Addon.iHCAversion := 1;
  Addon.iItCounts[5] := 7;
  Addon.dOptionValues[5][15] := 4.5;
  Stream := TMemoryStream.Create;
  try
    Stream.WriteBuffer(Addon, SizeOf(Addon));
    Stream.Position := 0;
    Check(ReadMandAddon(Stream, Converted, True) and (Converted.Formulas[5].iItCount = 7)
      and (Converted.Formulas[5].dOptionValue[15] = 4.5), 'old add-on');
    Stream.Position := 0;
    Check(ReadLegacyImageTail(Stream, 16, 48, Converted) and
      (Stream.Position = SizeOf(Addon)), 'ID 16 short add-on without colors');
    Stream.Clear;
    Check(ReadLegacyImageTail(Stream, 0, 48, Converted) and
      (Stream.Position = 0), 'ID 0 lights only');
    Stream.Size := 1136;
    FillChar(Stream.Memory^, 1136, $FF);
    Stream.Position := 0;
    Check(ReadLegacyImageTail(Stream, 4, 48, Converted) and
      (Stream.Position = 1136), 'ID 4 padding only');
    Stream.Size := 1136 + 48 * 4;
    Stream.Position := 0;
    Check(ReadLegacyImageTail(Stream, 7, 48, Converted) and
      (Stream.Position = 1136) and (Converted.Formulas[5].iItCount = 7),
      'ID 7 colors after opaque padding');
    Stream.Size := Stream.Size - 1;
    Stream.Position := 0;
    Check(not ReadLegacyImageTail(Stream, 15, 48, Converted), 'ID 15 truncated colors');
  finally
    Stream.Free;
  end;
end;

procedure CheckTransfers;
var
  D, Back: TDiskMandHeader10;
  A, Addon: THeaderCustomAddon;
  Stream: TShortStream;
  Lights, CopyLights: array[0..11] of TSiLight5;
  Colors: array[0..11] of Cardinal;
  MC, CopyMC: array[0..11] of TMCrecord;
  L: TMandLayout;
  Failed: Boolean;
begin
  D := Default(TDiskMandHeader10);
  D.MandId := 44;
  D.Width := 4;
  D.Height := 3;
  A := Default(THeaderCustomAddon);
  A.bHCAversion := MandAddonVersion;
  A.Formulas[5].dOptionValue[15] := 2.5;
  FillChar(Lights, SizeOf(Lights), $A5);
  FillChar(Colors, SizeOf(Colors), $5A);
  FillChar(MC, SizeOf(MC), 42);
  Stream := TShortStream.Create;
  try
    Stream.Limit := 831;
    Failed := False;
    try
      WriteMandParams(Stream, D, A);
    except
      on EWriteError do Failed := True;
    end;
    Check(Failed, 'short header write');
    Stream.Clear;
    Stream.Limit := High(Integer);
    WriteMandParams(Stream, D, A);
    Check(ReadMandScene(Stream, mfParameters, Back, Addon), 'retry');
    Stream.Size := MandParameterSize - 1;
    Back.Width := -1;
    Addon.bHCAversion := 0;
    Check(not ReadMandScene(Stream, mfParameters, Back, Addon) and
      (Back.Width = -1) and (Addon.bHCAversion = 0), 'short add-on, destination unchanged');
    Stream.Clear;
    WriteMandImage(Stream, D, A, Lights, []);
    Check(MandLayout(D, mfImage, L) and (Stream.Size = L.RequiredSize), 'image without colors');
    Check(ReadMandScene(Stream, mfImage, Back, Addon) and
      (Addon.Formulas[5].dOptionValue[15] = 2.5), 'read image add-on');
    Stream.WriteBuffer(Colors, SizeOf(Colors));
    Check(ReadMandScene(Stream, mfImage, Back, Addon) and
      (Stream.Position = L.ColorOffset), 'image with colors');
    Check(PLongWord(PByte(Stream.Memory) + L.ColorOffset)^ = $5A5A5A5A, 'color offset');
    Stream.Position := L.PixelOffset;
    ReadMandPixels(Stream, CopyLights, SizeOf(Lights));
    Check(CompareMem(@Lights, @CopyLights, SizeOf(Lights)), 'light plane');
    Stream.Size := Stream.Size - 1;
    Check(not ReadMandScene(Stream, mfImage, Back, Addon), 'truncated color plane');
    Stream.Clear;
    WriteMandMC(Stream, D, A, MC);
    Check(ReadMandScene(Stream, mfMonteCarlo, Back, Addon), 'Monte Carlo');
    ReadMandPixels(Stream, CopyMC, SizeOf(CopyMC));
    Check(CompareMem(@MC, @CopyMC, SizeOf(MC)), 'Monte Carlo pixels');
    Stream.Size := Stream.Size - 1;
    Check(not ReadMandScene(Stream, mfMonteCarlo, Back, Addon), 'truncated Monte Carlo');
    Stream.Position := MandParameterSize;
    Failed := False;
    try
      ReadMandPixels(Stream, CopyMC, SizeOf(CopyMC));
    except
      on EReadError do Failed := True;
    end;
    Check(Failed, 'short pixel read');
  finally
    Stream.Free;
  end;
end;

begin
  CheckOffsets;
  CheckLegacy;
  CheckText;
  CheckTransfers;
  CheckCorpus;
  WriteLn('PASS scene files and offsets');
end.
