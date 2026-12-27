unit MandHeaderIO;

{$mode delphi}

interface

uses TypeDefinitions;

type
  TMandAuthorSlice = packed array[0..13] of Byte;
  TMandAuthorBytes = packed array[0..1] of TMandAuthorSlice;

  // IDs 7..19. ID 7 stops after the first 148 bytes of lighting.
  TDiskMandHeader9 = packed record
    Params: array[0..377] of Byte;
    Unused: array[378..409] of Byte;
    Extra: array[410..431] of Byte;
    Light: TLightingParas8;
  end;

  // Six-slot Win32 storage, IDs 20..44. The two scalar regions have the
  // same packed layout in TMandHeader10 on both Win32 and Win64.
  TDiskMandHeader10 = packed record
    MandId, Width, Height, Iterations: LongInt;
    Params: array[16..377] of Byte;
    sDEcombS: Single;
    AuthorBytes: TMandAuthorBytes;          // 382, opaque before ID 41
    sDOFZsharp2: Single;                    // 410
    iMaxIts, iMaxItsF2: LongInt;
    DEmixColorOption, MCcontrast: Byte;
    sM3dVersion: Single;
    TilingOptions: LongInt;
    Light: TLightingParas9;                 // 432
  end;

function SupportedMandHeaderID(MandId: LongInt): Boolean;
// Apply only when preparing to render. A raw file round trip keeps the original bytes.
procedure ApplyMandRenderDefaults(var Header: TMandHeader10);
procedure DecodeLegacyHeader(const Disk: TDiskMandHeader9; var Header: TMandHeader8);
procedure CopyLegacyParams(const Old: TMandHeader8; var Header: TMandHeader10);
function ValidMandAuthor(const Name: AnsiString): LongBool;
function DecodeMandAuthors(const Disk: TDiskMandHeader10): AuthorStrings;
function PackMandAuthors(const Authors: AuthorStrings): TMandAuthorBytes;

// Initialize a fresh Header before decoding. Existing PHCustomF[0..5] and
// PCFAddon stay attached. All conversions leave the destination alone on failure.
function TryDecodeMandHeader(const Disk: TDiskMandHeader10;
  var Header: TMandHeader10): Boolean;
// Retain the original Disk for an unchanged file. Pass its AuthorBytes here
// to update scalar fields without interpreting or normalizing those bytes.
function TryEncodeMandHeader(const Header: TMandHeader10;
  const AuthorBytes: TMandAuthorBytes; var Disk: TDiskMandHeader10): Boolean;
// A normal save stamps the destination with an author-capable ID and version.
function TryBuildMandHeader(const Header: TMandHeader10;
  const Authors: AuthorStrings; MandId: LongInt; Version: Single;
  var Disk: TDiskMandHeader10): Boolean;

implementation

{$ifdef ENDIAN_BIG}
  {$fatal The six-slot Mandelbulb header requires little-endian storage}
{$endif}
{$if SizeOf(TDiskMandHeader10) <> 840}
  {$fatal Unexpected six-slot disk header size}
{$endif}
{$if SizeOf(TDiskMandHeader9) <> 704}
  {$fatal Unexpected legacy disk header size}
{$endif}
{$if SizeOf(TMandHeader10) <> 812 + 7 * SizeOf(Pointer)}
  {$fatal Unexpected six-slot runtime header size}
{$endif}

const
  PrefixSize = 382;
  SuffixSize = SizeOf(TDiskMandHeader10) - PrefixSize - SizeOf(TMandAuthorBytes);

function SupportedMandHeaderID(MandId: LongInt): Boolean;
begin
  Result := (MandId >= 20) and (MandId <= 44);
end;

procedure ApplyMandRenderDefaults(var Header: TMandHeader10);
begin
  with Header do
  begin
    if MandId < 21 then
    begin
      if mZstepDiv < s001 then mZstepDiv := s03;
      bPlanarOptic := 0;
    end;
    if MandId < 23 then sRaystepLimiter := 1;
    if MandId < 24 then bStereoMode := 0;
    if MandId < 35 then TilingOptions := 0;
    if MandId < 36 then iOptions := iOptions and $FFFB;
    if MandId < 40 then iOptions := iOptions and $FFFD;
    if MandId < 42 then bNewOptions := 0;
  end;
end;

procedure DecodeLegacyHeader(const Disk: TDiskMandHeader9; var Header: TMandHeader8);
begin
  Move(Disk.Params, Header.MandId, SizeOf(Disk.Params));
  Header.PCustomF := nil;
  Move(Disk.Extra, Header.newBuffer, SizeOf(Disk.Extra));
  Header.Light := Disk.Light;
end;

procedure CopyLegacyParams(const Old: TMandHeader8; var Header: TMandHeader10);
begin
  // The old PCustomF pointer at 378 became a Single. Leave the live
  // references alone. The caller converts lighting and upgrades defaults.
  Move(Old.MandId, Header.MandId, 378);
  Header.sDEcombS := 0;
  Move(Old.newBuffer, Header.sDOFZsharp2, SizeOf(Old.newBuffer));
end;

function ValidMandAuthor(const Name: AnsiString): LongBool;
var
  I, Count: Integer;
begin
  if Length(Name) > 16 then Exit(False);
  Count := 0;
  for I := 1 to Length(Name) do
    if Name[I] in [' ', '0'..'9', 'A'..'Z', 'a'..'z'] then Inc(Count);
  Result := (Name = '') or (Count > Length(Name) div 2);
end;

function DecodeAuthor(const Bytes: TMandAuthorSlice): AnsiString;
var
  I, B, Shift, Value: Integer;
begin
  Result := '';
  for I := 0 to 15 do
  begin
    B := (I * 7) div 8;
    Shift := (I * 7) mod 8;
    Value := Bytes[B] shr Shift;
    // Only characters starting at bits 2..7 need the next byte. The
    // sixteenth character fits entirely in byte 13, starting at bit 1.
    if Shift > 1 then Value := Value or (Bytes[B + 1] shl (8 - Shift));
    Value := Value and $7F;
    if Value = 0 then Break;
    Result := Result + AnsiChar(Value);
  end;
end;

function DecodeMandAuthors(const Disk: TDiskMandHeader10): AuthorStrings;
begin
  Result[0] := '?';
  Result[1] := '';
  if (Disk.MandId < 41) or not SupportedMandHeaderID(Disk.MandId) then Exit;
  Result[0] := DecodeAuthor(Disk.AuthorBytes[0]);
  Result[1] := DecodeAuthor(Disk.AuthorBytes[1]);
  if (Result[0] = '') or not ValidMandAuthor(Result[0]) then Result[0] := '?';
  if not ValidMandAuthor(Result[1]) then Result[1] := '';
end;

function PackMandAuthors(const Authors: AuthorStrings): TMandAuthorBytes;
var
  N, I, B, Shift, Value: Integer;
begin
  FillChar(Result, SizeOf(Result), 0);
  for N := 0 to 1 do
    for I := 0 to 15 do
    begin
      if I >= Length(Authors[N]) then Break;
      B := (I * 7) div 8;
      Shift := (I * 7) mod 8;
      Value := (Ord(Authors[N][I + 1]) and $7F) shl Shift;
      Result[N][B] := Result[N][B] or (Value and $FF);
      if Shift > 1 then Result[N][B + 1] := Value shr 8;
    end;
end;

function TryDecodeMandHeader(const Disk: TDiskMandHeader10;
  var Header: TMandHeader10): Boolean;
begin
  Result := SupportedMandHeaderID(Disk.MandId);
  if not Result then Exit;
  Move(Disk.MandId, Header.MandId, PrefixSize);
  Move(Disk.sDOFZsharp2, Header.sDOFZsharp2, SuffixSize);
end;

procedure CopyScalarFields(const Header: TMandHeader10; var Disk: TDiskMandHeader10);
begin
  Move(Header.MandId, Disk.MandId, PrefixSize);
  Move(Header.sDOFZsharp2, Disk.sDOFZsharp2, SuffixSize);
end;

function TryEncodeMandHeader(const Header: TMandHeader10;
  const AuthorBytes: TMandAuthorBytes; var Disk: TDiskMandHeader10): Boolean;
begin
  Result := SupportedMandHeaderID(Header.MandId);
  if not Result then Exit;
  CopyScalarFields(Header, Disk);
  Disk.AuthorBytes := AuthorBytes;
end;

function TryBuildMandHeader(const Header: TMandHeader10;
  const Authors: AuthorStrings; MandId: LongInt; Version: Single;
  var Disk: TDiskMandHeader10): Boolean;
begin
  Result := (MandId >= 41) and SupportedMandHeaderID(MandId);
  if not Result then Exit;
  CopyScalarFields(Header, Disk);
  Disk.AuthorBytes := PackMandAuthors(Authors);
  Disk.MandId := MandId;
  Disk.sM3dVersion := Version;
end;

end.
