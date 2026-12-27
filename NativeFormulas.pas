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
{$I NativeOperators.inc}
{$I NativePolyhedra.inc}
{$I Native4D.inc}
{$I NativeBoxes.inc}
{$I NativeBoxVariants.inc}
{$I NativePowers.inc}
{$I NativeKoch.inc}
{$I NativeAxis.inc}

{$I NativeSources.inc}
{$I NativeExpressions.inc}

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
  Stock: array[0..126] of TNativeFormula = (
    (Name: '_FlipXZc'; DE: -1; Apply: NativeFlipXZc;
     Digest: 'DA7CD1DC47CC6A55720BE4A7CAA4E9484D761860B1564D7590B5768116E0B779'),
    (Name: '_FlipYZc'; DE: -1; Apply: NativeFlipYZc;
     Digest: '2BC09709155AAF79DB2C0D54BC40EDED12B961ACA0C15808B2EE276A18A12D67'),
    (Name: '_reciprocalY2'; DE: -1; Apply: NativereciprocalY2;
     Digest: '6548FC08EF64ED512B31378880A2B626EB7D57C4E63F5F37F639C61A46046FEE'),
    (Name: '_reciprocalZ2'; DE: -1; Apply: NativereciprocalZ2;
     Digest: '9089D52C36268564DB98B163B3C25742D90B05B9973F8FA173DE4F4553B9B56A'),
    (Name: '_reciprocalX3'; DE: -1; Apply: NativereciprocalX3;
     Digest: '346A76555A7223CDCBCA67BD036C38F5B9EA54B509888C58F9B99704F5C9E60F'),
    (Name: '_reciprocalY3'; DE: -1; Apply: NativereciprocalY3;
     Digest: 'B406A40AD7A051CC073F333A0749FCE160896D0609874FC9BE9BB409A9A1CF5D'),
    (Name: '_reciprocalZ3'; DE: -1; Apply: NativereciprocalZ3;
     Digest: '597736B632183DBC8BDD1CBD9E27E1EB84B08C1CFC2E547C4F37B2C2A27606E9'),
    (Name: '_reciprocalZ3b'; DE: -1; Apply: NativereciprocalZ3b;
     Digest: '3BD1E2C9B2F046FE54E09910D33143F75331BB8A2FDB472AB6E954D9A8911AB6'),
    (Name: '_LogX'; DE: -1; Apply: NativeLogX;
     Digest: 'A07DC84DA83FEA11D1AF3FA066965DA7D3002F4A2FAB6D38C2DA5E7EDD63C3A1'),
    (Name: '_LogY'; DE: -1; Apply: NativeLogY;
     Digest: '6BCD98264B7E12024795470E434A986BBB3AAB164843C747BCDE38345288911F'),
    (Name: '_LogZ'; DE: -1; Apply: NativeLogZ;
     Digest: '329E24FBEE646DF40159721845717DF8F767427B299FA8FEE2A4F9D056ACFDB7'),
    (Name: '_SinhX'; DE: -1; Apply: NativeLogX;
     Digest: 'E7BA10AEA6E8CF365DE816035FEB45079D6A2D0225F360BD89CA3DB07CEB2E05'),
    (Name: '_SinhY'; DE: -1; Apply: NativeSinhY;
     Digest: 'D300DB6FACCC4683250CFC8ECCC9D2C2D2E285DB725A840302A5BC76F3D56ECA'),
    (Name: '_SinhZ'; DE: -1; Apply: NativeSinhZ;
     Digest: '43DAE8F396B46507E0075B84CC04DD48FE661D17E6274365FDE452F63FE39965'),
    (Name: '_HopSqrtX'; DE: -1; Apply: NativeHopSqrtX;
     Digest: '4873C01549B904CB9397F84E967B7E644A36AB11317DF6FD9E72E8A26743D478'),
    (Name: '_HopSqrtY'; DE: -1; Apply: NativeHopSqrtY;
     Digest: 'B7673B02B1FABD08D86174CBE1A62A45C37A1DD769C83BC8F8CC50F4E3047942'),
    (Name: '_HopSqrtZ'; DE: -1; Apply: NativeHopSqrtZ;
     Digest: 'DC2364950A81BBCC46F70F2A90F931E48464B4B757611C0E788A8F3D35BC5EE8'),
    (Name: '_NeoSqrX'; DE: -1; Apply: NativeNeoSqrX;
     Digest: '22EB430BEB833DCC855D9476A48D4BD9AEE4A89EC7C925B7977A7AD034C96C31'),
    (Name: '_NeoSqrY'; DE: -1; Apply: NativeNeoSqrY;
     Digest: '5F19AEAA39BB21C163B8EFB9BE77EB2F914C5A25F39D18FE7686F4C5B89ECA97'),
    (Name: '_NeoSqrZ'; DE: -1; Apply: NativeNeoSqrZ;
     Digest: '058B454CBFE84392926595B1BBBF11236DC17730DDF1C9D1C1B3BB032D2DA203'),
    (Name: '_CelticMode'; DE: -1; Apply: NativeCelticMode;
     Digest: '0B916984D1ACC93536F0F2943C82C43021984518B506EFCF0D571AB6C21E8D6F'),
    (Name: '_skew'; DE: -1; Apply: Nativeskew;
     Digest: '7DF47DABF3F4F50A62454CFDB8261E2226A92892648413FD9952F618D9BCA1F7'),
    (Name: '_juliax2'; DE: -1; Apply: Nativejuliax2;
     Digest: '591248363D1679FDFC434C20E05526344709DF8B3F2A99FBFC0B1169D242B98A'),
    (Name: '_PartlyJulia'; DE: -1; Apply: NativePartlyJulia;
     Digest: '5FDB43F3D68B66CB69DFBCA6ABA68F9BAA2E68655F00D0A0A89C0D3CFDEF1230'),
    (Name: '_MaxClipping'; DE: -1; Apply: NativeMaxClipping;
     Digest: 'A458E0C086FCA8E95BAAFE7201D7FB0A046E29D4D80B944F42CF69225D94A3A8'),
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
     Digest: '175804573FE0505D178934F8567DEF000035882E5373D4CCDB6F01F9FEE8B28F'),
    (Name: '_addC'; DE: -1; Apply: NativeaddC;
     Digest: 'F2E47069A97B4C30EE353AAC85BF595472553224300D8A1DE111BF4A7A5E679F'),
    (Name: '_AmazingBox'; DE: 2; Apply: NativeAmazingBox;
     Digest: 'A3E18AD5FB97EAF275534D24E5B4BECE03110384940EDFA90B8FE93D3F2E06CE'),
    (Name: '_FoldingTetra3d'; DE: -1; Apply: NativeFoldingTetra3d;
     Digest: '5218901ADA763BE70A9E975C85F7E4FCB0B8AEA0187AD83F801C3172CDEBEE9C'),
    (Name: '_helispiral'; DE: -1; Apply: Nativehelispiral;
     Digest: '6F09CC7C37FE5466D6A39EA78CCDAD0534FF0B5A5284B7AF370C10F2261FA7B2'),
    (Name: '_invcylindrical'; DE: -1; Apply: Nativeinvcylindrical;
     Digest: 'B4ECCF41F6BF6E3AA582FB9F03230BEC83B2A8775798B396F781739C01534B94'),
    (Name: '_ngon'; DE: -1; Apply: Nativengon;
     Digest: '4A05415FC034E58510978C8B751A198E2BCC0DEAB81B6ED2DE57BE1132C262F9'),
    (Name: '_PolyFold-sym'; DE: -1; Apply: NativePolyFoldsym;
     Digest: 'B3B0469B9D299990F612EEAEFDB23B39B1A5999AD52A11EF250D4B24E3E260C6'),
    (Name: '_PolyFolding'; DE: -1; Apply: NativePolyFolding;
     Digest: '096ECFE77CD89A8177A1F0F2621660492E83BB28D5EE14CD71A85CA7D5583840'),
    (Name: '_recFold'; DE: -1; Apply: NativerecFold;
     Digest: 'FCC226D257ABDA598A9F9AE170762CC7251DA1E2C4B581138DB672A757A9B1A5'),
    (Name: '_reciprocalX2'; DE: -1; Apply: NativereciprocalX2;
     Digest: '1EA9243BAD2354D669F3CF6C7EEDD247102E01140BC8F19B0F74FC763E0E31FD'),
    (Name: '_reciprocalX3b'; DE: -1; Apply: NativereciprocalX3b;
     Digest: 'A9A679D08CEE10F0F6042670DE7439E085D98F0C9B94FA2F93B3E3D229AFEA57'),
    (Name: '_reciprocalY3b'; DE: -1; Apply: NativereciprocalY3b;
     Digest: '49DBF0ABACDB96B2EDFE978F2E775E233571D337DF96C129AEC2EB2B8537C110'),
    (Name: '_RotatedFolding'; DE: -1; Apply: NativeRotatedFolding;
     Digest: '475A80DCCF13202B915CEE203F6D99CF056C723CFAD6289A120E077A1BFADBDB'),
    (Name: '_ScaleC4d'; DE: 5; Apply: NativeScaleC4d;
     Digest: '8477CA02273ADF254DD957DD1DEAC3C073187D66638ABB2854FEB61808A8BF1C'),
    (Name: '_SinY'; DE: -1; Apply: NativeSinY;
     Digest: '10C0FEAE136B76C8620FB9C3EEA1B43DD56BBA0B0E13B6EEE53B4DFFE128D5ED'),
    (Name: '_Transform'; DE: -1; Apply: NativeTransform;
     Digest: 'E23A99E1CF4A6F27A79377F2BCF2978CD35BF05A652B897DA0627BF56BB5FE18'),
    (Name: '_Translate'; DE: -1; Apply: NativeTranslate;
     Digest: '3ACDCB61881B9007CD1A66A33887D8A13AE7541BD3120472B582E2AC9A09B706'),
    (Name: '_TranslateC4d'; DE: -1; Apply: NativeTranslateC4d;
     Digest: 'ACA72CF8B072CCE46646DDCC4F0710787B34F3C669C746ADD7042C94E195505E'),
    (Name: '_updateC'; DE: -1; Apply: NativeupdateC;
     Digest: 'DE5CDAD9BD1066351CC84865C92382B74E9A9D69AA3402DD0EC2E443B3FE7C33'),
    (Name: 'ABoxPlatinumB'; DE: 2; Apply: NativeABoxPlatinumB;
     Digest: 'DA9765DABDB8C3A1EFCA5625234F9BFF006771EEB5C1255636D9E3BCC31E090C'),
    (Name: 'ABoxSphereOffset4d'; DE: 5; Apply: NativeABoxSphereOffset4d;
     Digest: '15CC557C8F1BD5CD41DC3F64C6146C463788BBF7B55E1A6C3C06A0A5661D879B'),
    (Name: 'ABoxVSShapes'; DE: 11; Apply: NativeABoxVSShapes;
     Digest: '8CBFF1BE38251B45D7C2A7B53F5D470027934CAC8E60051E328BE2681A27B0F0'),
    (Name: 'Aexion1'; DE: 4; Apply: NativeAexion1;
     Digest: 'AD9A768C159B5C26CE5ECCE82263E4C26CDCCFC4865D59B24A1D1B48BEAA2AD8'),
    (Name: 'ASurfMod1'; DE: 2; Apply: NativeASurfMod1;
     Digest: '7A74868B3E54D0CFE79201E76D988305CCF45110D5C3FA939219138B402740AE'),
    (Name: 'ATetraVS'; DE: 11; Apply: NativeATetraVS;
     Digest: 'B03F38428CA4A48938F6E6C5AF12E60313B82A956ABB62C11CA8FFE2C83BCD9B'),
    (Name: 'Benesi3Pow2'; DE: 0; Apply: NativeBenesi3Pow2;
     Digest: 'E107E43DB926AFA2D72E0794C8B390E940FA588DAFF011493B6C0B6504941D4F'),
    (Name: 'CantorIFS'; DE: 2; Apply: NativeCantorIFS;
     Digest: '00B07FA86ED74D576F30DE71F2F22AEE49EEB598093032087C4B0FD2FB2BF0BB'),
    (Name: 'DodecahedronIFS'; DE: 2; Apply: NativeDodecahedronIFS;
     Digest: 'C8D4B30C7E120FAE531206142E88CC64188275BFE3002FEB1181963089036E1C'),
    (Name: 'genIFS'; DE: 2; Apply: NativegenIFS;
     Digest: '8CEF62CC4BC5B70CA6CE4E2495F7749E6B08B526E341AD7E97AF467D35C787FD'),
    (Name: 'IcosahedronIFS'; DE: 2; Apply: NativeIcosahedronIFS;
     Digest: '021FA5AF9C368962846EDF51494B81115A4952497D24029E4F09EF7A794C455A'),
    (Name: 'IdesFormula'; DE: 0; Apply: NativeIdesFormula;
     Digest: 'C974714DC49D210A231F8006E0489D02CCB513D278F14A70A2E0AF1A8ED7AF2D'),
    (Name: 'KaliLinCombSSE2sm'; DE: 0; Apply: NativeKaliLinCombSSE2sm;
     Digest: 'C39EDFDFBD8DC3A0DD79C8354C27801403767D2468A0F364B24246A776E980A4'),
    (Name: 'koch_cube'; DE: 2; Apply: Nativekochcube;
     Digest: '21ED99A9217C164BC392474981A4054CB5E9A31C8D2D4AF824A9952FF36A43CC'),
    (Name: 'koch_oct'; DE: 2; Apply: Nativekochoct;
     Digest: '04AFCBA911D92CE9201DEC465B8771EFEDCE65F7E68CE70154A0C96D0BFCFE9D'),
    (Name: 'Makin4D p2a'; DE: 4; Apply: NativeMakin4Dp2a;
     Digest: '840DE7BC84DA131ED77065BEEA8F71CFAFB8091F6FE3A53D682D60C6865F29C2'),
    (Name: 'Mandalex'; DE: 2; Apply: NativeMandalex;
     Digest: '08F0A72F7D59C77DBD4A07734569507268F0DE46751D41743F65214DFF4084E8'),
    (Name: 'MengerHyper'; DE: 2; Apply: NativeMengerHyper;
     Digest: '18EFA9BA1162E95E6DC18B474B9DE6554867D12C1E23BA899D592B69BB86A26E'),
    (Name: 'MengerIFS'; DE: 2; Apply: NativeMengerIFS;
     Digest: '6A95B84374B4E1E9B53E59D64C57D8DBC2DA8B7F08936195C247AE41E888013E'),
    (Name: 'MengerIFSplus'; DE: 2; Apply: NativeMengerIFSplus;
     Digest: 'E8EE799965D5177CA744957DB2038EEFF56D0D046B405850B27E4136212CA920'),
    (Name: 'MengerKochV2'; DE: 2; Apply: NativeMengerKochV2;
     Digest: '5BE602A6E0F59F22A88C833C9C9CDB83E18F028DF329A97B966B35FB032D12A4'),
    (Name: 'MixPinski4'; DE: 6; Apply: NativeMixPinski4;
     Digest: '83F7E02389574E986281D199EE8C402034BCD9B883AB0BB86DB8945E633119E8'),
    (Name: 'MixPinski4ex'; DE: 6; Apply: NativeMixPinski4ex;
     Digest: '10E2F0D7E88419B02603133EC4E6AABDCB43380B2AB6D98A5E9809404A0B0014'),
    (Name: 'OctahedronIFS'; DE: 2; Apply: NativeOctahedronIFS;
     Digest: 'D05BD7369A9BBAFBF37551FA57C19D8D99E9F399AB917A135E05A7773DFC24E2'),
    (Name: 'PseudoXDB'; DE: 0; Apply: NativePseudoXDB;
     Digest: 'B8E8D6001903631D3EE67096040C7B5E4461ED28BBCF274DD339A470EB5A4ECB'),
    (Name: 'Quadrat3D'; DE: 0; Apply: NativeQuadrat3D;
     Digest: '35244971E92D6EEFA1E961ECC8B09493E9B95E555C6CB338F3AFC80FFC0149A9'),
    (Name: 'Riemann2'; DE: 0; Apply: NativeRiemann2;
     Digest: '815B275151789F06D0308CC81DF07BE0DD3B2C9B1DA13BEBD3DAC3F61A1BF457'),
    (Name: 'Sierpinski3alt'; DE: 2; Apply: NativeSierpinski3alt;
     Digest: '0BA6DB659E14C7F5F8C2C94BEBD92A0B6B6CC175856F22CCAE6DD3E509113E04'),
    (Name: 'Sierpinski4ex'; DE: 6; Apply: NativeSierpinski4ex;
     Digest: '59CE38C714CACA496ED5C8D25694ACD1C7363F1E2F186BC4397BD7B2E3E3AF6C'),
    (Name: 'TrifoxComplexAngles'; DE: 0; Apply: NativeTrifoxComplexAngles;
     Digest: '60AF786F711DA84DF496BE626975C997BE656407057EEC4814566EBA0DA16CC1'),
    (Name: 'logspIFS'; DE: 20; Apply: NativelogspIFS;
     Digest: '2FE7CD3E3BD5EAFD43BCA9BE042E3AF13E2138BAD344B59B16C3ED6E690426A5'),
    (Name: 'Trans-KochIFS'; DE: 21; Apply: NativeTransKochIFS;
     Digest: '63F56F378DA4F44E6B21129735EEC10741421EDC2E55AFB432AE85A3A803E663')
  );

function FindStock(const Name: String): PNativeFormula;
var I: Integer;
begin
  for I := Low(Stock) to High(Stock) do
    if SameText(Name, Stock[I].Name) then Exit(@Stock[I]);
  for I := Low(SourceStock) to High(SourceStock) do
    if SameText(Name, SourceStock[I].Name) then Exit(@SourceStock[I]);
  for I := Low(StockExpressions) to High(StockExpressions) do
    if SameText(Name, StockExpressions[I].Name) then Exit(@StockExpressions[I]);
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
