program render_checks;

{$mode delphi}
{$apptype console}

uses Interfaces, Windows, Classes, Graphics, SysUtils, TypeDefinitions, Math3D,
     DivUtils, CustomFormulas, ImageProcess, FileHandling, MB3DMaps, PNMReader;

procedure Check(OK: Boolean; const What: String);
begin
  if OK then Exit;
  Writeln('FAIL ', What);
  Halt(1);
end;

{$ifdef CPU64}
procedure CheckSelection;
var
  Addon: THeaderCustomAddon;
  I: Integer;
begin
  Addon := Default(THeaderCustomAddon);
  Check(PortableFormulaError(Addon) <> '', 'empty orbit');
  Addon.Formulas[0].iItCount := 1;
  for I := 0 to 20 do
  begin
    Addon.Formulas[0].iFnr := I;
    Check((PortableFormulaError(Addon) = '') = (I in [0..6,8,9]), 'slot 1 id '+IntToStr(I));
  end;
  Addon.Formulas[0].iFnr := 4;
  Addon.Formulas[5].iFnr := 20;
  Check(PortableFormulaError(Addon) = '', 'inactive external slot');
  Addon.Formulas[5].iItCount := 1;
  PutStringInCustomF(Addon.Formulas[5].CustomFname, 'nonstock');
  Check(Pos('"nonstock" in slot 6', PortableFormulaError(Addon)) > 0, 'external at end');
  Addon.Formulas[5].CustomFname[4] := 10;
  Check(Pos(#10, PortableFormulaError(Addon)) = 0, 'single-line diagnostic');
  Addon.Formulas[5].iItCount := 0;
  Addon.Formulas[1].iFnr := 20;
  Addon.bOptions1 := 1;
  Check(PortableFormulaError(Addon) <> '', 'interpolation calls zero-weight slot');
  Addon.Formulas[1].iFnr := 0;
  Check(PortableFormulaError(Addon) = '', 'built-in interpolation');
  Addon.bOptions1 := 2;
  Check(PortableFormulaError(Addon) <> '', 'empty second orbit');
  Addon.Formulas[1].iItCount := -1;
  Check(PortableFormulaError(Addon) <> '', 'uncounted second orbit');
  Addon.Formulas[1].iItCount := 1;
  Check(PortableFormulaError(Addon) = '', 'built-in combination');
  Addon.bOptions3 := 5;
  Check(PortableFormulaError(Addon) <> '', 'dIFS mix mode');
end;
{$endif}

procedure CheckMap(P: PByte);
const
  RGB: array[0..2] of Integer = (255, 119, 17);
var
  LM: TLightMap;
  V, N: TSVec;
  I, J, Kind, Squared: Integer;
  Expected: Double;
begin
  LM := Default(TLightMap);
  LM.LMWidth := 8;
  LM.LMHeight := 6;
  LM.sLMXfactor := LM.LMWidth;
  LM.sLMYfactor := LM.LMHeight;
  LM.iLMstart := PtrInt(P);
  LM.sIntensity := 0.75;
  for Kind := 0 to 1 do
  begin
    LM.iMapType := Kind;
    for I := 0 to (LM.LMWidth + 1) * (LM.LMHeight + 1) - 1 do
      if Kind = 0 then PCardinal(P)[I] := $FF7711
      else for J := 0 to 2 do PWord(P)[3 * I + 2 - J] := RGB[J] * 257;
    for Squared := 0 to 1 do
    begin
      V := GetLightMapPixel(0.94, 0.375, @LM, Squared <> 0, 1);
      N := GetLightMapPixelNN(0.125, 0.5, @LM, Squared <> 0, 0);
      for J := 0 to 2 do
      begin
        Expected := RGB[J] / 255;
        if Squared <> 0 then Expected := Sqr(Expected);
        Expected := Expected * LM.sIntensity;
        Check(Abs(N[J] - Expected) < 1e-6, 'nearest channel '+IntToStr(J));
        Check(Abs(V[J] - Expected) < 1e-6, 'spline channel '+IntToStr(J));
      end;
    end;
  end;
end;

procedure CheckTileLimits;
var H: TMandHeader10;
    Tile: TPoint;
    Border: Integer;
begin
  H := Default(TMandHeader10);
  H.Width := 60000;
  H.Height := 400;
  H.TilingOptions := 2 or (1 shl 7);
  Check(GetTileSize(@H).X = 0, 'must not clip a 30002 pixel tile');
  for Border := 1 to 3 do
  begin
    H.TilingOptions := 2 or (2 shl 7) or (Border shl 28);
    H.Width := 2 * (30000 - 2 * Border);
    H.Height := H.Width;
    Tile := GetTileSize(@H);
    Check((Tile.X = 30000) and (Tile.Y = 30000), 'exact padded tile limit');
    Inc(H.Height, 2);
    Check(GetTileSize(@H).X = 0, 'oversized padded height');
    Dec(H.Height, 2);
    Inc(H.Width, 2);
    Check(GetTileSize(@H).X = 0, 'oversized padded width');
  end;
  H.TilingOptions := 1;
  Check(GetTileSize(@H).X = 0, 'missing tile count');
  H.TilingOptions := 0;
  Check(GetTileSize(@H).X = 0, 'oversized full frame');
  H.Width := 1;
  H.Height := 1;
  Check(GetTileSize(@H).Y = 1, 'single pixel');
end;

procedure CheckHeightMapRows;
const
  W = 7;
  H = 5;
var
  LM: TLightMap;
  Lines: TStringList;
  X, Y, C: Integer;
  ID: TGUID;
  Path, Row: String;
  Pixel: TP3Word;
begin
  Check(CreateGUID(ID) = 0, 'height map file name');
  // Longer map names trigger a warning through the application's main form.
  Path := GetTempDir(False) + Copy(GUIDToString(ID), 2, 18) + '.pgm';
  LM := Default(TLightMap);
  Lines := TStringList.Create;
  try
    Lines.Add('P2');
    Lines.Add('7 5');
    Lines.Add('65535');
    for Y := 0 to H - 1 do
    begin
      Row := '';
      for X := 0 to W - 1 do Row := Row + ' ' + IntToStr(30000 + 100 * Y + X);
      Lines.Add(Trim(Row));
    end;
    Lines.SaveToFile(Path);
    Check(LoadLightMap(LM, Path, False, False, False, 0), 'load 16-bit PGM');
    Check((LM.iMapType = 1) and (LM.LMWidth = W) and (LM.LMHeight = H), 'PGM size');
    Pixel := TP3Word(LM.iLMstart);
    for Y := 0 to H do
      for X := 0 to W do
      begin
        for C := 0 to 2 do
          Check(Pixel^[C] = 30000 + 100 * (Y mod H) + X mod W, 'PGM row and wrap pixels');
        Inc(Pixel);
      end;
  finally
    FreeLightMap(@LM);
    Lines.Free;
    DeleteFile(Path);
  end;
end;

procedure CheckBinaryHeightMap;
const
  Prefix = 'P5'#10'# MB3D'#10'7'#9'5'#10;
var
  Reader: TPGM16Reader;
  LM: TLightMap;
  Path: String;
  ID: TGUID;
  Data: AnsiString;
  I, X, Y, C: Integer;
  Pixel: TP3Word;

  procedure Save(const Header, Bytes: AnsiString);
  var
    F: TFileStream;
  begin
    F := TFileStream.Create(Path, fmCreate);
    try
      F.WriteBuffer(Header[1], Length(Header));
      if Bytes <> '' then F.WriteBuffer(Bytes[1], Length(Bytes));
    finally
      F.Free;
    end;
  end;

  procedure Reject(const Header, Bytes: AnsiString);
  begin
    Save(Header, Bytes);
    try
      Reader.LoadFromFile(Path);
    except
      on E: Exception do Exit;
    end;
    Check(False, 'invalid binary PGM accepted');
  end;

begin
  Check(CreateGUID(ID) = 0, 'binary height map file name');
  Path := GetTempDir(False) + Copy(GUIDToString(ID), 2, 18) + '.pgm';
  LM := Default(TLightMap);
  Reader := TPGM16Reader.Create;
  try
    // Deliberately start the 16-bit raster with LF and a hash sign.
    Data := '';
    for I := 0 to 34 do
      Data := Data + AnsiChar(10 + I) + AnsiChar(35 + I);
    Save(Prefix + '65535'#10, Data);
    // Test the reader before the UI-level map loader, which reports
    // format errors through the main form.
    try
      Reader.LoadFromFile(Path);
    except
      on E: Exception do Check(False, 'load raw 16-bit PGM');
    end;
    Check(LoadLightMap(LM, Path, False, False, False, 0), 'wrap raw 16-bit PGM');
    Check((LM.iMapType = 1) and (LM.LMWidth = 7) and (LM.LMHeight = 5), 'raw PGM size');
    Pixel := TP3Word(LM.iLMstart);
    for Y := 0 to 5 do
      for X := 0 to 7 do
      begin
        I := (Y mod 5) * 7 + X mod 7;
        for C := 0 to 2 do
          Check(Pixel^[C] = (10 + I) * 256 + 35 + I, 'raw PGM sample and wrap');
        Inc(Pixel);
      end;
    Save('P5'#10'3 1'#10'255'#13#10, #32#0#255);
    Reader.LoadFromFile(Path);
    Check((Reader.Buffer[0] = 32) and (Reader.Buffer[1] = 0) and
      (Reader.Buffer[2] = 255), '8-bit PGM retains stored heights');
    Save('P5'#10'2 1'#10'65535'#13, #10#0#255#255);
    Reader.LoadFromFile(Path);
    Check((Reader.Buffer[0] = 2560) and (Reader.Buffer[1] = 65535), 'CR separator');
    Save('P5# magic'#10'3# width'#13#10'1# height'#10'255# depth'#10, #35#10#13);
    try
      Reader.LoadFromFile(Path);
    except
      on E: Exception do Check(False, 'comments beside PGM header tokens');
    end;
    Check((Reader.Buffer[0] = 35) and (Reader.Buffer[1] = 10) and
      (Reader.Buffer[2] = 13), 'PGM raster after last comment');
    Reject('P5'#10'1 1'#10'255 # not a comment'#10, #9);
    Reject(Prefix + '65535'#10, Copy(Data, 1, 69));
    Reject('P5'#10'1 1'#10'7'#10, #8);
    Reject('P5'#10'1 1'#10'65536'#10, #0#0);
    Reject('P5'#10'1 1'#10'65535'#10, #0#0#0);
    Reject('P5'#10'0 5'#10'65535'#10, '');
  finally
    FreeLightMap(@LM);
    Reader.Free;
    DeleteFile(Path);
  end;
end;

procedure CheckBitmapExport;
var
  Source, Saved: Graphics.TBitmap;
  Path: String;
  Stream: TFileStream;
  X, Y: Integer;
begin
  Path := SysUtils.GetTempFileName('', 'mb3');
  Source := Graphics.TBitmap.Create;
  Saved := Graphics.TBitmap.Create;
  try
    Source.PixelFormat := pf32bit;
    Source.SetSize(7, 5);  // 24-bit rows need padding
    for Y := 0 to 4 do
      for X := 0 to 6 do
        Source.Canvas.Pixels[X,Y] := $123456 + X * $100 + Y;
    Stream := TFileStream.Create(Path, fmCreate);
    try
      SaveBMP2FStream(Path, Source, pf24bit, Stream);
      Stream.Position := 0;
      Saved.LoadFromStream(Stream);
    finally
      Stream.Free;
    end;
    Check((Saved.Width = 7) and (Saved.Height = 5), 'bitmap dimensions');
    for Y := 0 to 4 do
      for X := 0 to 6 do
        Check(Saved.Canvas.Pixels[X,Y] = $123456 + X * $100 + Y, '24-bit bitmap color');
  finally
    Saved.Free;
    Source.Free;
    SysUtils.DeleteFile(Path);
  end;
end;

procedure CheckVoxelExport;
var
  Source: Graphics.TBitmap;
  Saved: TPortableNetworkGraphic;
  Path: String;
  Stream: TFileStream;
  Depth, Mode: Byte;
  X, Y: Integer;
begin
  Path := SysUtils.GetTempFileName('', 'mb3');
  Source := Graphics.TBitmap.Create;
  Saved := TPortableNetworkGraphic.Create;
  try
    Source.PixelFormat := pf32bit;
    Source.SetSize(13, 5);
    for Y := 0 to 4 do
      for X := 0 to 12 do
        if (X = 12 - Y) or (X = 2 * Y) then Source.Canvas.Pixels[X,Y] := clWhite
        else Source.Canvas.Pixels[X,Y] := clBlack;
    Save1bitPNG(Path + '.png', Source);
    Stream := TFileStream.Create(Path + '.png', fmOpenRead);
    try
      Stream.Position := 24;  // PNG signature, IHDR length/type and dimensions
      Stream.ReadBuffer(Depth, 1);
      Stream.ReadBuffer(Mode, 1);
      Check((Depth = 1) and (Mode = 0), 'one-bit grayscale PNG');
      Stream.Position := 0;
      Saved.LoadFromStream(Stream);
    finally
      Stream.Free;
    end;
    Check((Saved.Width = 13) and (Saved.Height = 5), 'voxel dimensions');
    for Y := 0 to 4 do
      for X := 0 to 12 do
        Check(Saved.Canvas.Pixels[X,Y] = Source.Canvas.Pixels[X,Y], 'voxel orientation and bits');
  finally
    Saved.Free;
    Source.Free;
    SysUtils.DeleteFile(Path + '.png');
    SysUtils.DeleteFile(Path);
  end;
end;

var
  Base: Pointer;
  I: Integer;
  L: TPLightVals;
begin
  CheckTileLimits;
  CheckHeightMapRows;
  CheckBinaryHeightMap;
  CheckBitmapExport;
  CheckVoxelExport;
  {$ifdef CPU64}
  CheckSelection;
  Base := nil;
  for I := 2 to 64 do
  begin
    Base := VirtualAlloc(Pointer(PtrUInt(I) shl 32), 65536,
      MEM_RESERVE or MEM_COMMIT, PAGE_READWRITE);
    if Base <> nil then Break;
  end;
  {$else}
  Base := VirtualAlloc(nil, 65536, MEM_RESERVE or MEM_COMMIT, PAGE_READWRITE);
  {$endif}
  Check(Base <> nil, 'native test allocation');
  try
    for I := 0 to 15 do
    begin
      L := TPLightVals(PByte(Base) + I);
      IniLVal(L);
      Check((PtrUInt(L.PLValigned) and 15 = 0) and
        (PtrUInt(L.PLValigned) >= PtrUInt(@L.LColSbuf[0])) and
        (PtrUInt(L.PLValigned) + SizeOf(TLValigned) <=
         PtrUInt(@L.LColSbuf[0]) + SizeOf(L.LColSbuf)), 'light table alignment');
    end;
    CheckMap(PByte(Base) + 32768);
    Writeln('PASS light tables and maps at ', IntToHex(PtrUInt(Base), SizeOf(Pointer) * 2));
  finally
    VirtualFree(Base, 0, MEM_RELEASE);
  end;
end.
