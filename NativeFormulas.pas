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

implementation

uses Classes, SysUtils, Math;

// FillCustomVBufWithVars packs options backwards starting below PVar - 8.
// The other side of PVar holds the constants read from the same file.
function OptionD(P: Pointer; Distance: PtrUInt): Double; inline;
begin
  Result := PDouble(PByte(P) - Distance)^;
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

// SHA-256 of each file in M3Formulas after normalizing CRLF to LF.
// Keep the dispatch table independent of local edits at build time.
const
  Stock: array[0..21] of TNativeFormula = (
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
     Digest: '0401EEE2876869AD35425CC92668D10E29CDFA7682D863A4A77C748EE8B1A332')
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
