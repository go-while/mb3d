unit MandFileIO;

{$mode delphi}

interface

uses Classes, TypeDefinitions, MandHeaderIO;

const
  MandAddonVersion = 16;
  MandParameterSize = SizeOf(TDiskMandHeader10) + SizeOf(THeaderCustomAddon);

type
  TMandFileKind = (mfParameters, mfImage, mfMonteCarlo);
  TMandLayout = record
    Width, Height: Integer;
    PixelCount, AddonOffset, PixelOffset, ColorOffset, RequiredSize: Int64;
  end;

// Offsets in six-slot files. For an image the optional color plane follows
// the add-on. Monte Carlo stores the add-on before the accumulated samples.
function MandLayout(const Disk: TDiskMandHeader10; Kind: TMandFileKind;
  out Layout: TMandLayout): Boolean;
function ReadMandAddon(Stream: TStream; var Addon: THeaderCustomAddon;
  AllowLegacy: Boolean): Boolean;
// For IDs 0 through 19, start after the light records and leave the
// stream at the optional colors or at EOF.
function ReadLegacyImageTail(Stream: TStream; MandId: Integer; PixelCount: Int64;
  var Addon: THeaderCustomAddon): Boolean;
function ReadMandScene(Stream: TStream; Kind: TMandFileKind;
  var Disk: TDiskMandHeader10; var Addon: THeaderCustomAddon;
  AllowLegacy: Boolean = False): Boolean;
procedure WriteMandParams(Stream: TStream; const Disk: TDiskMandHeader10;
  const Addon: THeaderCustomAddon);
procedure WriteMandImage(Stream: TStream; const Disk: TDiskMandHeader10;
  const Addon: THeaderCustomAddon; const Lights: array of TSiLight5;
  const Colors: array of Cardinal);
procedure WriteMandMC(Stream: TStream; const Disk: TDiskMandHeader10;
  const Addon: THeaderCustomAddon; const Pixels: array of TMCrecord);
procedure ReadMandPixels(Stream: TStream; var Buf; Bytes: Int64);

implementation

uses SysUtils;

{$if SizeOf(THeaderCustomAddon) <> 1136}
  {$fatal Unexpected add-on layout}
{$endif}
{$if (SizeOf(TSiLight5) <> 18) or (SizeOf(TMCrecord) <> 18)}
  {$fatal Unexpected light record size}
{$endif}

function MandLayout(const Disk: TDiskMandHeader10; Kind: TMandFileKind;
  out Layout: TMandLayout): Boolean;
var
  TX, TY, Crop: Integer;
begin
  Result := False;
  Layout := Default(TMandLayout);
  if not SupportedMandHeaderID(Disk.MandId) or
     (Disk.Width < 1) or (Disk.Height < 1) then Exit;
  Layout.Width := Disk.Width;
  Layout.Height := Disk.Height;
  if (Kind <> mfMonteCarlo) and (Disk.MandId >= 35) and (Disk.TilingOptions <> 0) then
  begin
    TX := Disk.TilingOptions and $7F;
    TY := (Disk.TilingOptions shr 7) and $7F;
    if (TX = 0) or (TY = 0) then Exit;
    Crop := (Disk.TilingOptions shr 28) and 3;
    if Crop = 0 then Crop := 1;
    // Account for both border strips before applying the existing tile limit.
    if (Disk.Width div TX > 30000 - 2 * Crop) or
       (Disk.Height div TY > 30000 - 2 * Crop) then Exit;
    Layout.Width := Disk.Width div TX + 2 * Crop;
    Layout.Height := Disk.Height div TY + 2 * Crop;
  end;
  Layout.AddonOffset := SizeOf(Disk);
  Layout.RequiredSize := MandParameterSize;
  if Kind = mfParameters then Exit(True);
  // GetTileSize limits image tiles. TMCForm.SizeOK accepts the full
  // positive SmallInt range and stores the noise estimate in TilingOptions.
  if Kind = mfImage then
  begin
    if (Layout.Width > 30000) or (Layout.Height > 30000) then Exit;
  end
  else if (Layout.Width > 32767) or (Layout.Height > 32767) then Exit;
  Layout.PixelCount := Int64(Layout.Width) * Layout.Height;
  if Kind = mfImage then
  begin
    Layout.PixelOffset := SizeOf(Disk);
    Inc(Layout.AddonOffset, Layout.PixelCount * SizeOf(TSiLight5));
    Layout.ColorOffset := Layout.AddonOffset + SizeOf(THeaderCustomAddon);
    Layout.RequiredSize := Layout.ColorOffset;
  end else begin
    Layout.PixelOffset := MandParameterSize;
    Inc(Layout.RequiredSize, Layout.PixelCount * SizeOf(TMCrecord));
  end;
  Result := True;
end;

function ReadMandAddon(Stream: TStream; var Addon: THeaderCustomAddon;
  AllowLegacy: Boolean): Boolean;
var
  A: THeaderCustomAddon;
  Old: THeaderCustomAddonOld;
  Version: Byte;
  I: Integer;
begin
  Result := False;
  if Stream.Read(Version, 1) <> 1 then Exit;
  Stream.Seek(-1, soCurrent);
  if Version = MandAddonVersion then
  begin
    if Stream.Read(A, SizeOf(A)) <> SizeOf(A) then Exit;
  end else begin
    if not AllowLegacy or (Version >= MandAddonVersion) then Exit;
    if (Stream.Read(Old, SizeOf(Old)) <> SizeOf(Old)) or
       (Old.iHCAversion <> Version) then Exit;
    A := Default(THeaderCustomAddon);
    A.bHCAversion := Version;
    for I := 0 to High(A.Formulas) do
      with A.Formulas[I] do
      begin
        iItCount := Old.iItCounts[I];
        iFnr := Old.iFormula[I];
        Move(Old.CustomFname[I], CustomFname, SizeOf(CustomFname));
        Move(Old.dOptionValues[I], dOptionValue, SizeOf(dOptionValue));
      end;
  end;
  Addon := A;
  Result := True;
end;

function ReadLegacyImageTail(Stream: TStream; MandId: Integer; PixelCount: Int64;
  var Addon: THeaderCustomAddon): Boolean;
var
  A: THeaderCustomAddon;
  Remaining: Int64;
begin
  Result := False;
  if (MandId < 0) or (MandId >= 20) or (PixelCount <= 0) then Exit;
  if MandId >= 16 then
  begin
    if not ReadMandAddon(Stream, A, True) then Exit;
  end else begin
    // Before ID 16 the original reader skipped a fixed space after the
    // light records. It did not interpret that space as formula settings.
    Remaining := Stream.Size - Stream.Position;
    if Remaining < 0 then Exit;
    if Remaining <= SizeOf(THeaderCustomAddon) then
    begin
      Stream.Position := Stream.Size;
      Exit(True);
    end;
    Stream.Seek(SizeOf(THeaderCustomAddon), soCurrent);
  end;
  Remaining := Stream.Size - Stream.Position;
  if (Remaining <> 0) and (Remaining div SizeOf(Cardinal) < PixelCount) then Exit;
  if MandId >= 16 then Addon := A;
  Result := True;
end;

function ReadMandScene(Stream: TStream; Kind: TMandFileKind;
  var Disk: TDiskMandHeader10; var Addon: THeaderCustomAddon;
  AllowLegacy: Boolean): Boolean;
var
  D: TDiskMandHeader10;
  A: THeaderCustomAddon;
  L: TMandLayout;
begin
  Result := False;
  Stream.Position := 0;
  if Stream.Read(D, SizeOf(D)) <> SizeOf(D) then Exit;
  if not MandLayout(D, Kind, L) or (L.AddonOffset >= Stream.Size) then Exit;
  Stream.Position := L.AddonOffset;
  if not ReadMandAddon(Stream, A, AllowLegacy and (Kind <> mfMonteCarlo)) then Exit;
  case Kind of
    mfParameters: if Stream.Size <> Stream.Position then Exit;
    mfImage: if (Stream.Size <> Stream.Position) and
      (Stream.Size <> Stream.Position + L.PixelCount * SizeOf(Cardinal)) then Exit;
    mfMonteCarlo: if Stream.Size < L.RequiredSize then Exit;
  end;
  Disk := D;
  Addon := A;
  Result := True;
end;

const
  ChunkSize = 64 * 1024 * 1024;

procedure Transfer(Stream: TStream; P: PByte; Bytes: Int64; Writing: Boolean);
var
  Count: LongInt;
begin
  if (Bytes < 0) {$ifndef CPU64}or (Bytes > High(SizeInt)){$endif} then
    raise EStreamError.Create('Pixel data exceeds the addressable buffer size');
  while Bytes > 0 do
  begin
    if Bytes > ChunkSize then Count := ChunkSize else Count := LongInt(Bytes);
    if Writing then Stream.WriteBuffer(P^, Count)
               else Stream.ReadBuffer(P^, Count);
    Inc(P, Count);
    Dec(Bytes, Count);
  end;
end;

procedure ReadMandPixels(Stream: TStream; var Buf; Bytes: Int64);
begin
  Transfer(Stream, @Buf, Bytes, False);
end;

procedure WriteMandParams(Stream: TStream; const Disk: TDiskMandHeader10;
  const Addon: THeaderCustomAddon);
begin
  Stream.WriteBuffer(Disk, SizeOf(Disk));
  Stream.WriteBuffer(Addon, SizeOf(Addon));
end;

procedure WriteMandImage(Stream: TStream; const Disk: TDiskMandHeader10;
  const Addon: THeaderCustomAddon; const Lights: array of TSiLight5;
  const Colors: array of Cardinal);
begin
  Stream.WriteBuffer(Disk, SizeOf(Disk));
  if Length(Lights) <> 0 then
    Transfer(Stream, @Lights[0], Int64(Length(Lights)) * SizeOf(TSiLight5), True);
  Stream.WriteBuffer(Addon, SizeOf(Addon));
  if Length(Colors) <> 0 then
    Transfer(Stream, @Colors[0], Int64(Length(Colors)) * SizeOf(Cardinal), True);
end;

procedure WriteMandMC(Stream: TStream; const Disk: TDiskMandHeader10;
  const Addon: THeaderCustomAddon; const Pixels: array of TMCrecord);
begin
  WriteMandParams(Stream, Disk, Addon);
  if Length(Pixels) <> 0 then
    Transfer(Stream, @Pixels[0], Int64(Length(Pixels)) * SizeOf(TMCrecord), True);
end;

end.
