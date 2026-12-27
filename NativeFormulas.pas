unit NativeFormulas;

{$mode delphi}

interface

uses TypeDefinitions;

type
  TNativeFormula = record
    Name: String[31];
    DE: Integer;
    Apply: ThybridIteration;
    Digest: String[64];
  end;
  PNativeFormula = ^TNativeFormula;

// Only installed files with the exact stock contents can select a callback.
// Return the checked bytes so the option parser never needs to reopen them.
function ReadNativeFormula(const FileName: String; out Body: RawByteString): PNativeFormula;
function NativeFormulaName(const Name: String): Boolean;
function NativeFormulaMap(const Formula: TCustomFormula; out MapNr: Integer): Boolean;

implementation

uses Classes, SysUtils, Math3D, Math;

// FillCustomVBufWithVars packs options backwards starting below PVar - 8.
// The other side of PVar holds the constants read from the same file.
function OptionD(P: Pointer; Distance: PtrUInt): Double; inline;
begin
  Result := PDouble(PByte(P) - Distance)^;
end;

function OptionS(P: Pointer; Distance: PtrUInt): Single; inline;
begin
  Result := PSingle(PByte(P) - Distance)^;
end;

function OptionI(P: Pointer; Distance: PtrUInt): Integer; inline;
begin
  Result := PInteger(PByte(P) - Distance)^;
end;

procedure RotateStock(var X, Y, Z: Double; P: Pointer; Distance: PtrUInt;
  Transpose: Boolean = False); inline;
var
  M: PSingle;
  A, B, C: Double;
begin
  M := PSingle(PByte(P) - Distance);
  if Transpose then
  begin
    A := X * M[0] + Y * M[-3] + Z * M[-6];
    B := X * M[-1] + Y * M[-4] + Z * M[-7];
    C := X * M[-2] + Y * M[-5] + Z * M[-8];
  end
  else
  begin
    A := X * M[0] + Y * M[-1] + Z * M[-2];
    B := X * M[-3] + Y * M[-4] + Z * M[-5];
    C := X * M[-6] + Y * M[-7] + Z * M[-8];
  end;
  X := A;
  Y := B;
  Z := C;
end;

function ExtIteration(It: TPIteration3D): TPIteration3Dext; inline;
begin
  Result := TPIteration3Dext(PByte(It) - PtrUInt(@TPIteration3Dext(nil)^.C1));
end;

{$I NativeMenger.inc}
{$I NativeSurf.inc}
{$I NativeTransforms.inc}
{$I NativeShapes.inc}
{$I NativeIFSTransforms.inc}
{$I NativeShapeSolids.inc}
{$I NativeShapeFolds.inc}
{$I NativeMaps.inc}

// Resolve the packed integer used by the callback. A map channel in a
// neighboring slot is a color selector and must never cause another load.
function NativeFormulaMap(const Formula: TCustomFormula; out MapNr: Integer): Boolean;
begin
  if (Formula.pCodePointer = @NativeHeightMapIFS) or
     (Formula.pCodePointer = @NativeMapTranslate) then
    MapNr := OptionI(Formula.pConstPointer16, 12)
  else if Formula.pCodePointer = @NativeABoxMapSFold then
    MapNr := OptionI(Formula.pConstPointer16, 44)
  else Exit(False);
  Result := True;
end;

// SHA-256 of each file in M3Formulas after normalizing CRLF to LF.
// Keep the dispatch table independent of local edits at build time.
const
  Stock: array[0..50] of TNativeFormula = (
    (Name: 'Menger3'; DE: 2; Apply: NativeMenger3;
     Digest: '124A4826E3AF5F7DAA2DF04C0EA809F9BCE3E31DC3A097DEC5B4790889CABC46'),
    (Name: 'SierpHilbert'; DE: 2; Apply: NativeSierpHilbert;
     Digest: 'C61DCE70C9B9005EB41AA420FCB532BA4146FF302963F964D2743076F6ED0468'),
    (Name: 'MsltoeSym2'; DE: 0; Apply: NativeMsltoeSym2;
     Digest: '8A331BEC7106AEB2F3CD3F20B8A1E625E7F18BCDFF2C10E99F00879B5C591A39'),
    (Name: 'Amazing Surf'; DE: 11; Apply: NativeAmazingSurf;
     Digest: '19F5CFA2CDD127A34851F7312C0226078AEA675CA9D17E6079B46B9EC70BE03D'),
    (Name: 'Amazing Surf 2'; DE: 2; Apply: NativeAmazingSurf2;
     Digest: 'FCBC96CB9086007D7E26E285021C2A35CFB1FC34349D04AC06C54FF5E4BE3C4C'),
    (Name: 'ABoxMod1'; DE: 2; Apply: NativeABoxMod1;
     Digest: '9308025518C342A2F88471BD751C4A7CE420A373BA105EFAC95E51098F9FABC3'),
    (Name: 'ABoxVaryScale2'; DE: 11; Apply: NativeABoxVaryScale2;
     Digest: '6132D6672CCE10D6D71DD9CA7A55FA71C1BA0FB48DA0276958208CDF89E27613'),
    (Name: 'GeneralQuat'; DE: 4; Apply: NativeGeneralQuat;
     Digest: '5968844DC59768D65B66D0A9FFE1B411A0ABE88D42042B37A05D95CDD63678EB'),
    (Name: 'ABoxModKali'; DE: 2; Apply: NativeABoxModKali;
     Digest: 'B949E367F007FA791FF82353DD0A15072CEB90E70E0ECFBABAC9F2E80B89C630'),
    (Name: '_AbsY'; DE: -1; Apply: NativeAbsY;
     Digest: '601FEFE3DE9464C3ABED99C12CF79FE186DBF0B5550E020326B193DC87C0607E'),
    (Name: '_Rotate'; DE: -1; Apply: NativeRotate;
     Digest: '34E751A8760FFB22C095F16FA270072301A686C624517EB778D83C3F1712A7E6'),
    (Name: '_RotateC'; DE: -1; Apply: NativeRotateC;
     Digest: 'AF56A8229A0818F09504D7C54FE33BB8E36AADC78B622652DBCB2558CCAB0C09'),
    (Name: '_FlipXYc'; DE: -1; Apply: NativeFlipXYc;
     Digest: 'AB58D5C2BDAF8727A24C2C053D96DCF48E083D032AE1AE56F35FE0E3F84264C9'),
    (Name: '_JuliaSets'; DE: -1; Apply: NativeJuliaSets;
     Digest: 'C1FD8E2AC9419583A38BB3B93C2DAEC128F4857803AECB6B955EE102C16D9E5E'),
    (Name: '_updateC2'; DE: -1; Apply: NativeupdateC2;
     Digest: '5631A9552D3A6F1AF30B77E86234AF1FAE08B94EBEA9D0904FD530361B8A1C36'),
    (Name: '_PartlyJuliaRoff'; DE: -1; Apply: NativePartlyJuliaRoff;
     Digest: '85392A20E14E8E30C695461146111AA876F2338E91FB4223EED1709288BB9A06'),
    (Name: '_SphereFolding1'; DE: -1; Apply: NativeSphereFolding1;
     Digest: 'FE4429A50D2EA74218B73DFE1FA38C2E429C7CB862BFFB853ECDC4A4732573EF'),
    (Name: 'ABoxSmoothFold'; DE: 11; Apply: NativeABoxSmoothFold;
     Digest: '08DF3DB7F001D128A144BC900F6D5BA7446344A87A91652833D48280875DDF93'),
    (Name: 'koch_surf'; DE: 2; Apply: Nativekochsurf;
     Digest: '6E44394B476B5971EEEE607D4B709E84AFC40AFBC0E12D068C6011317F9211FE'),
    (Name: 'TgladTetra'; DE: 0; Apply: NativeTgladTetra;
     Digest: '8EA4261E94C77BA5AD796D47E0CAB56E2BF5D29E155A6070ED244DDF9B411C1A'),
    (Name: '_Scaling'; DE: 2; Apply: NativeScaling;
     Digest: '6BF1874557DD4907396B3131F9D89427122051395DE30BFEE9815A5A636B10AB'),
    (Name: '_FoldingOct'; DE: -1; Apply: NativeFoldingOct;
     Digest: '0401EEE2876869AD35425CC92668D10E29CDFA7682D863A4A77C748EE8B1A332'),
    (Name: '_MapTranslate'; DE: -1; Apply: NativeMapTranslate;
     Digest: 'C900CB71CF11A7E3F2FAA9BBBDB7DD672843DAF3E6376F3B7FDBF7A9C95C2C0E'),
    (Name: 'ABoxMapSFold'; DE: 11; Apply: NativeABoxMapSFold;
     Digest: 'FA0323873E15124B9B7434C31867293E8A6D45154FE9571CA9CE4E4B4FDF2E46'),
    (Name: 'amazingIFS'; DE: 21; Apply: NativeamazingIFS;
     Digest: 'C985E51FA51AE5175130665C0A0D2BFCF6871510CDC2253E8A4A310A94724F3A'),
    (Name: 'Apollo2D-IFS'; DE: 21; Apply: NativeApollo2DIFS;
     Digest: 'BEB85CD5467B9CD8DB836A7C8580BE33DED69A1A6A866B0BF645536EAC794ED0'),
    (Name: 'boardIFS'; DE: 20; Apply: NativeboardIFS;
     Digest: '00D147D8B1A32BF29EB81996087440CF6B491F397BBB7AC16306AECDF269EFE9'),
    (Name: 'boxIFS'; DE: 20; Apply: NativeboxIFS;
     Digest: 'B720A2A47629DEBF5EEDEC43D8A05A93E8F586A205A06A3E6DF739E54FA3A366'),
    (Name: 'cayley2IFS'; DE: 21; Apply: Nativecayley2IFS;
     Digest: 'F20847C41EB767A14ED6DBCDB95FC1DECEBD5C31DCF43874216C796CC2CAFE56'),
    (Name: 'columnsIFS'; DE: 20; Apply: NativecolumnsIFS;
     Digest: 'F70C6128007FCF91F9226B1F626097136B5CCA4AD23FF1D22D8E0C3F7EDD6D86'),
    (Name: 'CommaIFS'; DE: 20; Apply: NativeCommaIFS;
     Digest: '0B85FC537B5A8AD63D6D5099E0BC3F481EED6D450A04974CE591F3BF7E2E45EF'),
    (Name: 'cubetubeIFS'; DE: 20; Apply: NativecubetubeIFS;
     Digest: 'ABB8F5978EF4A237FFE944DFEE501BB701FA33B56637EFACB7C02CDA0C0424A7'),
    (Name: 'cylinderIFS'; DE: 20; Apply: NativecylinderIFS;
     Digest: 'C39CD2098CEBDD7357A4227D4C81FCF7644F2D06D4384C8D11B15E2060BF4638'),
    (Name: 'FernTransform'; DE: 21; Apply: NativeFernTransform;
     Digest: '54E46665724C29B0C5716E6F120EDC8769609CF531CEE29A8642E706B549653C'),
    (Name: 'foldinghexIFS'; DE: 21; Apply: NativefoldinghexIFS;
     Digest: '7A142478BF725AC7254AD841961E1BC8918F4FB5327FE2A76904B2BA5C775AF3'),
    (Name: 'gnarly2IFS'; DE: 20; Apply: Nativegnarly2IFS;
     Digest: '5BAD0002B4F15BF9B19BB5897EA21A0E6AF0C176E81F095355B5D5948F7CAD8E'),
    (Name: 'HeightMapIFS'; DE: 20; Apply: NativeHeightMapIFS;
     Digest: 'A946A7B6E6D5C44C38E0E7034C51C681BF5D9F6ED54C1F8C3F3F6E983DD5FD49'),
    (Name: 'helixIFS'; DE: 20; Apply: NativehelixIFS;
     Digest: '0F32E63D74CD04A10035CBB73577F7D437FA1796781895FD5B4D8456021E275B'),
    (Name: 'hextgrid2IFS'; DE: 20; Apply: Nativehextgrid2IFS;
     Digest: 'D08E4CC4165CDE2773D1F312D8653A30634B0E9ADCB4800DB024C88F732EE6E9'),
    (Name: 'KnotsIFS'; DE: 20; Apply: NativeKnotsIFS;
     Digest: 'F91D9B211958B6DC6261E036C94706C82B292D83DB8DAD89DB697A7DFF6EDF85'),
    (Name: 'PiriformIFS'; DE: 20; Apply: NativePiriformIFS;
     Digest: '4FAD807D6918890195BE8084985A5FB3CFCAD0D6BDD0B05D68B4926CB8FDA6E6'),
    (Name: 'PolyFold-symIFS'; DE: 21; Apply: NativePolyFoldsymIFS;
     Digest: '591BE42621343563E4D53B648ED52A00E8C5779067E0871E5649695D52D728D6'),
    (Name: 'PolyPyraIFS'; DE: 20; Apply: NativePolyPyraIFS;
     Digest: '45C02C1CBC66D2311BCC1B498C104599D0396497F4F4F396DE17B7EF83A5F05E'),
    (Name: 'RoundedBox'; DE: 20; Apply: NativeRoundedBox;
     Digest: 'CCF2CFC70856AD3A38DBD2B1BC297819769A1D5A37AD7EFADD8E96CB61494A5C'),
    (Name: 'SphCageIFS'; DE: 20; Apply: NativeSphCageIFS;
     Digest: 'B4F2B0139BA3B9F1A766BC7AF2FA1F6FBAC4D27AE6529F49AB93021A741107E4'),
    (Name: 'SphereIFS'; DE: 20; Apply: NativeSphereIFS;
     Digest: 'FB8D648BB17A93947FED0840552755D97F03369707E1CDCEE742BD6A30B60B49'),
    (Name: 'TilingIFS'; DE: 21; Apply: NativeTilingIFS;
     Digest: '455C9BA9FEE872FD1C5EA9B9F011C05C7C8B7A3BD84A0BCA64D77C740A09ACC7'),
    (Name: 'TorusEllipIFS'; DE: 20; Apply: NativeTorusEllipIFS;
     Digest: '61DB13530D99FB7F316E451A2598EB7B392C17B64E03F80E144904AE4759B511'),
    (Name: 'TorusIFS'; DE: 20; Apply: NativeTorusIFS;
     Digest: '0E86778D74C66CA32CCF8BF6414376A4F6DC8224EF3C9DDEADD40A7037046AD8'),
    (Name: 'totoricalIFS'; DE: 21; Apply: NativetotoricalIFS;
     Digest: 'D194C475AD041F2F7D26828EEE8793F3ADA9C1D9E8B67BE0077A7473FFE51E64'),
    (Name: 'transformIFS'; DE: 21; Apply: NativetransformIFS;
     Digest: '175804573FE0505D178934F8567DEF000035882E5373D4CCDB6F01F9FEE8B28F')
  );

function FindStock(const Name: String): PNativeFormula;
var I: Integer;
begin
  for I := Low(Stock) to High(Stock) do
    if SameText(Name, Stock[I].Name) then Exit(@Stock[I]);
  Result := nil;
end;

function NativeFormulaName(const Name: String): Boolean;
begin
  Result := FindStock(Name) <> nil;
end;

// Windows CNG. The provider owns the hash object buffer on Windows 7+.
function BCryptOpenAlgorithmProvider(out Alg: Pointer; Name, Provider: PWideChar;
  Flags: Cardinal): LongInt; stdcall; external 'bcrypt.dll';
function BCryptCreateHash(Alg: Pointer; out Hash: Pointer; Obj: Pointer;
  ObjSize: Cardinal; Secret: Pointer; SecretSize, Flags: Cardinal): LongInt;
  stdcall; external 'bcrypt.dll';
function BCryptHashData(Hash, Data: Pointer; Size, Flags: Cardinal): LongInt;
  stdcall; external 'bcrypt.dll';
function BCryptFinishHash(Hash, Data: Pointer; Size, Flags: Cardinal): LongInt;
  stdcall; external 'bcrypt.dll';
function BCryptDestroyHash(Hash: Pointer): LongInt; stdcall; external 'bcrypt.dll';
function BCryptCloseAlgorithmProvider(Alg: Pointer; Flags: Cardinal): LongInt;
  stdcall; external 'bcrypt.dll';

function StockDigest(const Body: RawByteString): String;
var
  Alg, Hash: Pointer;
  Digest: array[0..31] of Byte;
  I: Integer;
begin
  Result := '';
  if BCryptOpenAlgorithmProvider(Alg, 'SHA256', nil, 0) <> 0 then Exit;
  try
    if BCryptCreateHash(Alg, Hash, nil, 0, nil, 0, 0) <> 0 then Exit;
    try
      if BCryptHashData(Hash, Pointer(Body), Length(Body), 0) <> 0 then Exit;
      if BCryptFinishHash(Hash, @Digest, SizeOf(Digest), 0) <> 0 then Exit;
      for I := Low(Digest) to High(Digest) do
        Result := Result + IntToHex(Digest[I], 2);
    finally
      BCryptDestroyHash(Hash);
    end;
  finally
    BCryptCloseAlgorithmProvider(Alg, 0);
  end;
end;

function ReadNativeFormula(const FileName: String; out Body: RawByteString): PNativeFormula;
var
  Entry: PNativeFormula;
  Stream: TFileStream;
  Size: Int64;
begin
  Result := nil;
  Body := '';
  if not SameText(ExtractFileExt(FileName), '.m3f') then Exit;
  Entry := FindStock(ChangeFileExt(ExtractFileName(FileName), ''));
  if Entry = nil then Exit;
  try
    Stream := TFileStream.Create(FileName, fmOpenRead or fmShareDenyWrite);
    try
      Size := Stream.Size;
      if (Size < 1) or (Size > 8192) then Exit;
      SetLength(Body, Size);
      Stream.ReadBuffer(Body[1], Size);
    finally
      Stream.Free;
    end;
  except
    on E: EStreamError do Exit;
    on E: EInOutError do Exit;
  end;
  Body := StringReplace(Body, #13#10, #10, [rfReplaceAll]);
  if StockDigest(Body) = Entry^.Digest then Result := Entry;
end;

end.
