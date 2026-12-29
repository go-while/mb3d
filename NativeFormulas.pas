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

procedure NativeAmazingSurf(var X, Y, Z, W: Double; It: TPIteration3D);
procedure NativePlaneTest(var X, Y, Z, W: Double; It: TPIteration3D);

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

{$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_ROTATE)}
{$push}
{$asmmode intel}
procedure RotateStock(var X, Y, Z: Double; P: Pointer;
  Distance: PtrUInt); overload; assembler; nostackframe;
asm
  // Win64 leaf. RCX/RDX/R8 point to X/Y/Z. R9 becomes M after subtracting
  // the fifth argument above the return address and 32 bytes of home space.
  sub r9,qword ptr [rsp+40]
  // Accumulate A and B in parallel, C separately, in X then Y then Z order.
  movsd xmm0,qword ptr [rcx]
  movapd xmm1,xmm0
  unpcklpd xmm0,xmm0
  movss xmm2,dword ptr [r9]
  movss xmm3,dword ptr [r9-12]
  unpcklps xmm2,xmm3
  cvtps2pd xmm2,xmm2
  mulpd xmm0,xmm2
  cvtss2sd xmm3,dword ptr [r9-24]
  mulsd xmm1,xmm3

  movsd xmm4,qword ptr [rdx]
  movapd xmm5,xmm4
  unpcklpd xmm4,xmm4
  movss xmm2,dword ptr [r9-4]
  movss xmm3,dword ptr [r9-16]
  unpcklps xmm2,xmm3
  cvtps2pd xmm2,xmm2
  mulpd xmm4,xmm2
  addpd xmm0,xmm4
  cvtss2sd xmm3,dword ptr [r9-28]
  mulsd xmm5,xmm3
  addsd xmm1,xmm5

  movsd xmm4,qword ptr [r8]
  movapd xmm5,xmm4
  unpcklpd xmm4,xmm4
  movss xmm2,dword ptr [r9-8]
  movss xmm3,dword ptr [r9-20]
  unpcklps xmm2,xmm3
  cvtps2pd xmm2,xmm2
  mulpd xmm4,xmm2
  addpd xmm0,xmm4
  cvtss2sd xmm3,dword ptr [r9-32]
  mulsd xmm5,xmm3
  addsd xmm1,xmm5

  // All inputs are read before any write, even for overlapping arguments.
  movsd qword ptr [rcx],xmm0
  movhpd qword ptr [rdx],xmm0
  movsd qword ptr [r8],xmm1
end;
{$pop}

procedure RotateStock(var X, Y, Z: Double; P: Pointer; Distance: PtrUInt;
  Transpose: Boolean); overload; inline;
{$else}
procedure RotateStock(var X, Y, Z: Double; P: Pointer; Distance: PtrUInt;
  Transpose: Boolean = False); inline;
{$endif}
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

procedure StoreFormulaXMM(It: TPIteration3D; A, B, C, D: Double); inline;
begin
  with ExtIteration(It)^ do
  begin
    FormulaXMM[0] := A;
    FormulaXMM[1] := B;
    FormulaXMM[2] := C;
    FormulaXMM[3] := D;
  end;
end;

{$I NativeMenger.inc}
{$I NativeSurf.inc}
{$I NativeTransforms.inc}
{$I NativeShapes.inc}
{$I NativeIFSTransforms.inc}
{$I NativeShapeSolids.inc}
{$I NativeSurfaces.inc}
{$I NativeRelief.inc}
{$I NativeShapeFolds.inc}
{$I NativeMaps.inc}

// The i386 projection keeps the reciprocal and both cross products in
// x87 registers. A finite basis can have a length squared outside the
// Double range, and either projection can cancel before the final scale.
{$push}
{$asmmode intel}
function PlaneTexturePoint(PX, PY, PZ, NX, NY, NZ, Scale: Double): TVec3D;
var
  U, V: Double;
  TargetCW, SavedCW: Word;
  UseX: Boolean;
begin
  // Compare to the original Single value before entering the x87 block.
  UseX := Abs(NX) > s011;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld NZ; fld NY; fld NX
    cmp UseX,0; je @UseY
    // U = (NZ / L, 0, 1 / L). Preserve the unusual third
    // component of HybridCustomIFStest when |NX| > 0.11.
    fld st(2); fmul st(0),st(0); fld st(1); fmul st(0),st(0)
    faddp; fsqrt; fld1; fdivrp
    fldz; fld st(4); fmul st(0),st(2)
    fld st(3); fchs; fmulp st(2),st(0)
    jmp @Project
  @UseY:
    // U = (0, -NZ / L, NY / L)
    fld st(2); fmul st(0),st(0); fld st(2); fmul st(0),st(0)
    faddp; fsqrt; fld1; fdivrp
    fld st(3); fchs; fmul st(0),st(1)
    fld st(3); fmulp st(2),st(0); fldz
  @Project:
    // Stack now holds Ux, Uy, Uz, NX, NY, NZ.
    fld st(0); fmul PX; fld st(2); fmul PY; faddp
    fld st(3); fmul PZ; faddp; fmul Scale; fstp U
    // V = N cross U. Accumulate X and Z before Y as in Win32.
    fld st(5); fmul st(0),st(2); fld st(5); fmul st(0),st(4); fsubrp
    fxch; fmul st(6),st(0); fxch st(4); fmul st(3),st(0)
    fmulp st(2),st(0); fxch st(4); fmulp st(3),st(0)
    fsubrp st(2),st(0); fsubp st(3),st(0)
    fmul PZ; fxch; fmul PX; faddp; fxch; fmul PY; faddp
    fmul Scale; fstp V
    fnclex; fldcw SavedCW
  end;
  Result[0] := U;
  Result[1] := V;
  Result[2] := 0;
end;
{$pop}

// Original built-in no. 8. The orbit stays unchanged. An optional XY
// map supplies the color trap in the basis used by the Win32 routine.
procedure NativePlaneTest(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Ext: TPIteration3Dext;
  NX, NY, NZ: Double;
  Map, Channel: Integer;
  Pos, Sample: TVec3D;
begin
  P := It^.PVar;
  NX := OptionD(P, 32);
  NY := OptionD(P, 24);
  NZ := OptionD(P, 16);
  It^.Rout := ((Z * NZ + X * NX) + Y * NY) - OptionD(P, 40);
  if OptionI(P, 68) = 0 then It^.Rout := Abs(It^.Rout);
  Map := OptionI(P, 52);
  if Map = 0 then Exit;
  Channel := OptionI(P, 56) and 3;
  if Channel > High(Sample) then
    raise Exception.Create('Invalid testIFS map channel');
  Pos := PlaneTexturePoint(X, Y, Z, NX, NY, NZ, OptionD(P, 48));
  Ext := ExtIteration(It);
  Sample := Ext^.PMapFunc2(@Pos, Map, Ext^.FormulaMaps);
  It^.Dfree1 := (Sample[Channel] + OptionS(P, 60)) * OptionS(P, 64);
end;
{$I NativeOperators.inc}
{$I NativePolyhedra.inc}
{$I NativePolyFolds.inc}
{$I Native4D.inc}
{$I NativeQuaternions.inc}
{$I NativeRadial.inc}
{$I NativeRotations.inc}
{$I NativeCycles.inc}
{$I NativeSpatial.inc}
{$I NativeGeneral.inc}
{$I NativeTessellations.inc}
{$I NativeBoxes.inc}
{$I NativeBoxVariants.inc}
{$I NativePowers.inc}
{$I NativeKoch.inc}
{$I NativeAxis.inc}
{$I NativeConditions.inc}
{$I NativeBranches.inc}

{$I NativeSources.inc}
{$I NativeExpressions.inc}
{$I NativeDiagnostic.inc}

// Resolve the packed integer used by the callback. A map channel in a
// neighboring slot is a color selector and must never cause another load.
function NativeFormulaMap(const Formula: TCustomFormula; out MapNr: Integer): Boolean;
begin
  if (Formula.pCodePointer = @NativeHeightMapLimIFS) or
     (Formula.pCodePointer = @NativeHeightMapIFS) or
     (Formula.pCodePointer = @NativeSphereHeightMap) or
     (Formula.pCodePointer = @NativeCylinderHeightMap) or
     (Formula.pCodePointer = @NativeCylinderHMVoid) or
     (Formula.pCodePointer = @NativeTorusHMVoid) or
     (Formula.pCodePointer = @NativeHeightMap2IFS) or
     (Formula.pCodePointer = @NativeSphereHMVoid) or
     (Formula.pCodePointer = @NativeMapTranslate) then
    MapNr := OptionI(Formula.pConstPointer16, 12)
  else if Formula.pCodePointer = @NativePlaneTest then
  begin
    MapNr := OptionI(Formula.pConstPointer16, 52);
    if MapNr = 0 then Exit(False);
  end
  else if Formula.pCodePointer = @NativeABoxMapSFold then
    MapNr := OptionI(Formula.pConstPointer16, 44)
  else Exit(False);
  Result := True;
end;

// SHA-256 of each file in M3Formulas after normalizing CRLF to LF.
// Keep the dispatch table independent of local edits at build time.
const
  Stock: array[0..347] of TNativeFormula = (
    (Name: '_MobiusTpx'; DE: 0; Apply: NativeMobiusTpx;
     Digest: 'EF05ACE52CD630C52C3C05EF2946FD459CB83E838184889DCF8060548F778DFD'),
    (Name: '_IFS_tess'; DE: 0; Apply: NativeIFStess;
     Digest: '9A1B891C0153FE7F051C5526CB3DA58DD3D7EC3647A3F03C89003D612DB2DA79'),
    (Name: '_e_3Dtess'; DE: 0; Apply: Nativee3Dtess;
     Digest: '4AC3403D3DB8362C48F998F99A5E8C11AB2B3E0DAA8C8EFAE374C6D11EFF5F7F'),
    (Name: 'TetraFolding Pow2'; DE: 0; Apply: NativeTetraFoldingPow2;
     Digest: '1D4E1CF592275A345758589AF82E72E67666FC7AEC54F2AE3882D5001928FD35'),
    (Name: '_PartlyJuliaR'; DE: -1; Apply: NativePartlyJuliaR;
     Digest: 'C1CD7D51EFEF0AED3126283BAE3682AFC990B16EAA800980989DB2C098444D26'),
    (Name: '_GenCWarp'; DE: -1; Apply: NativeGenCWarp;
     Digest: '4E0C796AE46F27E1932DC605139A76B0AF284D9483E5FC75431A8FCAE019F81C'),
    (Name: 'General'; DE: 0; Apply: NativeGeneral;
     Digest: '211D1068B045A6E5DFCDD45A3B039E39A6A059FB80A3C8883E5EF1C4F8DC45B8'),
    (Name: '_BStellahedron_F_Sphere'; DE: -1; Apply: NativeBStellahedronFSphere;
     Digest: 'E46E3F399D76067CF434E093954392FA1B4711DF5B68704F7406E3F679D42992'),
    (Name: '_FoldingIcosa'; DE: -1; Apply: NativeFoldingIcosa;
     Digest: '8A3A9638221E25AFE181C54B01CF9907ADC2826B0F134B3D8AC2900A2AF62569'),
    (Name: '_FoldingInfy'; DE: -1; Apply: NativeFoldingInfy;
     Digest: 'ABE48CE7CFCC02E3FDEFE2810F533BBD8158E80C3BF00EEDD183558F10D208F6'),
    (Name: '_kamtor'; DE: -1; Apply: Nativekamtor;
     Digest: 'D2724EFCB4688ECD71AE3CDD3971FE3623CE5D81697D68CC52E3BC03B05327CA'),
    (Name: '_kamtorcut'; DE: -1; Apply: Nativekamtorcut;
     Digest: 'DD1909604CBDB112EB4B0F11008EBAA18F69AD64958E2604A21EB06295425B66'),
    (Name: '_FoldingCTetra3d'; DE: -1; Apply: NativeFoldingCTetra3d;
     Digest: '7C998DBE8561A95AA8F1783D6FF082229458A9D084CCE21B4112D336DF1716B0'),
    (Name: '_Fold45single'; DE: -1; Apply: NativeFold45single;
     Digest: '8F09175E5C0C7F5DD09FD32D6491BD23461CF042461BA46C8CD9696F5DD187D8'),
    (Name: '_Fold45double'; DE: -1; Apply: NativeFold45double;
     Digest: '4D72D23CD1E7FCDE3BE0914D95F82BD6B7A87FA5C18FC0A598EC90CD17267561'),
    (Name: '_FoldingTetraKaleid'; DE: -1; Apply: NativeFoldingTetraKaleid;
     Digest: '8EEE4B1DF47B831C4781C5A64102DDC6BAABB66BE80B6F5D9B1B779FDC36EADF'),
    (Name: 'BT1Pine'; DE: 0; Apply: NativeBT1Pine;
     Digest: '545CD29AC06C21AEEDEF755862268BBCACD23E3A7FDB6C5CD092C181DBD7D031'),
    (Name: 'BT1Pinegon'; DE: 0; Apply: NativeBT1Pinegon;
     Digest: 'E5A172FDD829A4E30DF4DB67604F0200D9267578FB7D4CB763D6011C55F0A5D1'),
    (Name: 'TalisTpx'; DE: 0; Apply: NativeTalisTpx;
     Digest: '4CF2C27E75F3577B0770C5C457D3648E829BBDA218C6B9350390FAC221EF50CE'),
    (Name: 'TgladTetra2'; DE: 0; Apply: NativeTgladTetra2;
     Digest: '1CB30986CE5FF6D96A542E64405ABEB157937F8398EF0F2FAB365310A0D32CE6'),
    (Name: 'BT1Pinehedron'; DE: 0; Apply: NativeBT1Pinehedron;
     Digest: 'EAD8D1125A40513BBC3F0A508C984852139588549DCA5D591B9191FFA9F9706E'),
    (Name: 'TgladDihed2'; DE: 0; Apply: NativeTgladDihed2;
     Digest: '036708BA5D8ABCF1D8FA4EAA98332BC8136DDCE1CAF7276F0630945A77C20F54'),
    (Name: 'TgladDihed'; DE: 0; Apply: NativeTgladDihed;
     Digest: '131DF2693EB3B693F9D7151929D44B7EA11F8DF95D399E10C89B8C4AC21BA883'),
    (Name: 'BulboxP-2'; DE: 0; Apply: NativeBulboxP2;
     Digest: 'A7418A28B44577AB9CA8FA1C60E22D19D1FE2F8AA4737D9445682898FE43E0D0'),
    (Name: 'Ikenagabulb'; DE: 0; Apply: NativeIkenagabulb;
     Digest: 'A7CB9142BF61E2049AC561C29A288397B48BAFDBC7418420D2CB3285FCF77574'),
    (Name: '_RotateRnd'; DE: -1; Apply: NativeRotateRnd;
     Digest: '6F8A024B25A11D5FE5212BF6530E9907364F0E3605751F219C6A6A13260B3009'),
    (Name: '_TranslateRnd'; DE: -1; Apply: NativeTranslateRnd;
     Digest: 'CDFD21414CC8F12996685F7CD8AA9CF37E3059D107533B8AC0B097FCE54E8400'),
    (Name: '_RotatePlaneOnIts'; DE: -1; Apply: NativeRotatePlaneOnIts;
     Digest: 'CEB4174DF948A6D058CB8CCF6D305D9EC725C7A68E8B7D41884FFECD60522035'),
    (Name: '_RotateXYonIts'; DE: -1; Apply: NativeRotateXYonIts;
     Digest: '2773C03919D3769C5B7A169DD1E233B53FAB92648C000748152D4B50EC667888'),
    (Name: '_gnarl2D_2fast'; DE: -1; Apply: Nativegnarl2D2fast;
     Digest: '1A9824A67B46776BC0EEC782096FF7F3FBB11476679636104FDE234CF4DA79E0'),
    (Name: '_dynamicfast'; DE: -1; Apply: Nativedynamicfast;
     Digest: '15D5DE5DE5C34A323613EA9A221AB18185A3620BDE8C9D53B4D0809DC9E1190E'),
    (Name: '_gnarl2Dfast'; DE: -1; Apply: Nativegnarl2Dfast;
     Digest: '8763B30806F69B84608DE01615A9CBFC399B8658941D70739C4BE8CC7D708B01'),
    (Name: '_gnarl3Dfast'; DE: -1; Apply: Nativegnarl3Dfast;
     Digest: '80A99F211AA9C3773F1ECC0FFA2AF8BF5632893A71B7FDD91A82A276764B87F4'),
    (Name: '_RotateXYonItsP'; DE: -1; Apply: NativeRotateXYonItsP;
     Digest: 'DB177B7D96DAD637AAE3D4747E35B2EB01A5B444AF40E01EE5F01E6AA4A9FFDA'),
    (Name: 'GenIntPower'; DE: 0; Apply: NativeGenIntPower;
     Digest: 'AD1F01A76525A8AF2D532D2C899A3CFD0878D9DD9D27B4C5E199A389B48B883C'),
    (Name: '_IntPowRotateC'; DE: -1; Apply: NativeIntPowRotateC;
     Digest: 'F8B91561497E567AA4BF1F3712A30CAFE8462D1F4759AC9F090A1FA00495A10B'),
    (Name: 'ManowarBulb'; DE: 0; Apply: NativeManowarBulb;
     Digest: '5FDB657B9094180CDD97E77AC82F792B094CF9F73E429D7DBBDAE0C5647AE629'),
    (Name: '_DEComb_ISph_Plane'; DE: 0; Apply: NativeDECombISphPlane;
     Digest: 'C765EF639256386374B5F67BC27F30F394981926457D9EAE2371F592F85D375C'),
    (Name: 'IQ-bulb old'; DE: 0; Apply: NativeIQbulbold;
     Digest: '15D369417E30EC5FD1B13077287F01FCA6351A6381E6D0EB582484245ADD686F'),
    (Name: 'MagVsXYZabs2'; DE: 0; Apply: NativeMagVsXYZabs2;
     Digest: 'BA8545CB26888A27FA0FC141F17990F4A28A529DECC21FA26B166F773E7F1E9A'),
    (Name: 'MagVsXYZabs3'; DE: 0; Apply: NativeMagVsXYZabs3;
     Digest: 'FC51F4275760FB2392A3673CEA9922932D172C068FA3A60AB674BC22E3623F3C'),
    (Name: 'MagVsXYZmsw'; DE: 0; Apply: NativeMagVsXYZmsw;
     Digest: '877086F06EB10404272558D250F3D9930A9FF5A82E55AE6A0B5A50A6320C3497'),
    (Name: 'IQ_NormBulb_NoYZ'; DE: 0; Apply: NativeIQNormBulbNoYZ;
     Digest: '0E9C6F9B8319B1E25DA74184DA5BFF69AA03ACCD4CA948BF1D9486A8008D4930'),
    (Name: 'IQ_PineTree_NoYZ'; DE: 0; Apply: NativeIQPineTreeNoYZ;
     Digest: '1A0EA0CFC7F3E6E0034A97FC1F3F65FB93E43A0C51995FD79FD6F43E2CD526C8'),
    (Name: 'IQ-bulb'; DE: 0; Apply: NativeIQbulb;
     Digest: 'CCFB1A4F7CE315732F3CD145C1E703A68DD49BFD161F90154D3532530A25DDE6'),
    (Name: 'IQ_NormBulb'; DE: 0; Apply: NativeIQNormBulb;
     Digest: '47CF22E0DDA86F2ADD95BF73297CC8B82B44AC8B18AF5CE9BEF967B530B6B5A2'),
    (Name: 'IQ_PineTree'; DE: 0; Apply: NativeIQPineTree;
     Digest: 'BB2C266A7408F7873D36465508D0F0D4CA160A4FF19D5B032D2D36AF7E9523E1'),
    (Name: 'MandelView'; DE: 0; Apply: NativeMandelView;
     Digest: 'C1AB7B406B09F32C693F655A3ED1637B47DFBD7CBD119B926F562B09404E94B4'),
    (Name: 'MagVsXYZabs'; DE: 0; Apply: NativeMagVsXYZabs;
     Digest: 'A174C886B06853C8A89024CF2ADDC994D57C38723036D2D7C7B9F684B446F051'),
    (Name: 'MagVsXYZ'; DE: 0; Apply: NativeMagVsXYZ;
     Digest: 'D4690F5B8AFC4EA696EF4AE8BE9D05059A7AA5ACC726BED8695BADB938A5D3C6'),
    (Name: 'MsltoeFoldQuat'; DE: 0; Apply: NativeMsltoeFoldQuat;
     Digest: 'ABAE86390F8588613159251E46C1E2CA230E1D1DFDA4FD51E685E615FEBE5469'),
    (Name: 'MsltoeSym3'; DE: 0; Apply: NativeMsltoeSym3;
     Digest: '669B9893F7B9450466971DB153D0A670C1B726992E08EA13F50E5F65DF3FD63F'),
    (Name: 'MsltoeSym4'; DE: 0; Apply: NativeMsltoeSym4;
     Digest: 'FE226AD87D2FF3D387DBA98D931C4C56FFE4E65210C67233A532350627A96A06'),
    (Name: 'Msltoe_Sym'; DE: 0; Apply: NativeMsltoeSym;
     Digest: '9324F7F5F77E2C9300F128AD78B1C35CA5A431503AAE72909218811039034902'),
    (Name: 'Makin3D-3-4'; DE: 0; Apply: NativeMakin3D34;
     Digest: '8BFE7A8CDB8BC295C318B322FCDA143594C54A4B183A157BDF01606F491D93EA'),
    (Name: 'Makin-NSR-tri'; DE: 0; Apply: NativeMakinNSRtri;
     Digest: 'A8E941FD607D969A8ED15A1A89E05B6B203445C994C7115024E86075FE68DD9D'),
    (Name: 'Aex-TorusPow'; DE: 0; Apply: NativeAexTorusPow;
     Digest: 'C8A25A976C65D4EF07803381B7C0455B3BE15EB730379F3888F1034EFA6198F7'),
    (Name: 'Aex-Octo'; DE: 0; Apply: NativeAexOcto;
     Digest: '366A2F444678C3E3156E0222980C105F83CB3F63F3024C098D811D4FE90FD7B5'),
    (Name: 'Ruckerbulb'; DE: 0; Apply: NativeRuckerbulb;
     Digest: '67DCB13FBB3AAB33DF3DE0BF06AABB3ED98B88F765BC773208DB67812C897CC6'),
    (Name: 'Quad3Db'; DE: 0; Apply: NativeQuad3Db;
     Digest: 'ADF1AAC5F758ECCAAD1216AF496130470A06EDC67F8E06C998AEC7F129433ED6'),
    (Name: 'Quintic'; DE: 0; Apply: NativeQuintic;
     Digest: 'DB546FA72E6562DBB3A14D6FBE84F5DAC353CD461B83E1A1C3AABF365130DEB9'),
    (Name: 'Beth1522'; DE: 0; Apply: NativeBeth1522;
     Digest: 'D18F81C577D5A5C14C473BEF12C074422895E2D7F4909EBF9D8B25E5C5061310'),
    (Name: 'Beth651'; DE: 0; Apply: NativeBeth651;
     Digest: 'F2392CDFC154CF6C35D95DB489D252CD6481C9DC03844DB8E0AE599A88233CD3'),
    (Name: 'Beth1032'; DE: 0; Apply: NativeBeth1032;
     Digest: '369DF4B53375F9F1D27AC9748D8A2C545B605390A6B3275EDA082DB5FC241D72'),
    (Name: 'Fuzzy'; DE: 0; Apply: NativeFuzzy;
     Digest: 'B76E439AD1EF111F27F88FB000A20781F14E79F69C6E559DA49303FFF69F8CAD'),
    (Name: 'Riemann'; DE: 0; Apply: NativeRiemann;
     Digest: 'F4EC2BC1361EBA6C5A84650D527CF138429278102D7BE8F47AB75DE09021644C'),
    (Name: '_Exp4D'; DE: 4; Apply: NativeExp4D;
     Digest: '4148E6B72F2A99188B8AD9037EFB1ADF3CA870E805921D25A6C78C55DBB981A6'),
    (Name: '_Log4D'; DE: 4; Apply: NativeLog4D;
     Digest: 'A0584813A1F77B7AE22D2D9136115BCE8E333706BBBFCF698354ED2DE5C0E872'),
    (Name: '_setw'; DE: 4; Apply: Nativesetw;
     Digest: 'F9485FE0D9FA97EAB32BF2AD37B762FB4BC21C64A1CBBFFBFBFDC2522FC1A9C5'),
    (Name: 'hyperd_1'; DE: 4; Apply: Nativehyperd1;
     Digest: 'B971B4139036A56067FEC2B4F38DEF049DE0A0D4BD751F723BD41BBA7DEB20BD'),
    (Name: '_Sin4Dplus'; DE: 4; Apply: NativeSin4Dplus;
     Digest: '2A54876FE324EC05A4E47914694D32B3541CE602B66A1C12595B3F71E78D79C8'),
    (Name: '_Atan4D'; DE: 4; Apply: NativeAtan4D;
     Digest: '472E924F2110DAAF95C604F1906FFF05DFD2B1B5541734E71678666D9D5EAB1F'),
    (Name: 'Makin4D p4a'; DE: 4; Apply: NativeMakin4Dp4a;
     Digest: 'C9DAC3FB92C76F380DDC46B37538A88448F20D02F53B75B93BB7E547A49A6220'),
    (Name: 'Barnsley2_4Dc'; DE: 4; Apply: NativeBarnsley24Dc;
     Digest: '1624C83856245628DCAB2B28F5C8BF6B6BDCEC9D91EE18E512FA838001B95D53'),
    (Name: 'Barnsley2_4Dnc'; DE: 4; Apply: NativeBarnsley24Dnc;
     Digest: 'CCA6335B50691D953A311D8844082739D01164925E7AAE8A822768F36396889B'),
    (Name: 'PG-bulb'; DE: 4; Apply: NativePGbulb;
     Digest: '8BD6890D12E00AA95586286C88EB8DAA6D5C641853AA0A72FE4C60987D2A003F'),
    (Name: 'Barnsley4Dc2'; DE: 4; Apply: NativeBarnsley4Dc2;
     Digest: '32D281DE874FF09A73669AFDA6FE7BF011609A67D682449743AFE3DA0AA2B88F'),
    (Name: 'Makin4D p8a'; DE: 4; Apply: NativeMakin4Dp8a;
     Digest: '44DA3A5AFB611001129A481AE76246857F02B2D333F40D04C1330DE4A0B2FC73'),
    (Name: 'Barnsley4Dc'; DE: 4; Apply: NativeBarnsley4Dc;
     Digest: 'B332125AF8DAC6738C3096B0EC6A6B60FC15A22955D90B6B7EDD00143DDFE360'),
    (Name: 'Barnsley4Dnc'; DE: 4; Apply: NativeBarnsley4Dnc;
     Digest: '8338F1286AF79B04E4F2ADC504AACD638FED0AE0EF697942518D45745745C811'),
    (Name: 'Magnet4D'; DE: 4; Apply: NativeMagnet4D;
     Digest: '271CDE491CF07AF29FD353C7A817CB9ABBD59993B792F8A3A73248679553C260'),
    (Name: '_Tanh4D'; DE: 4; Apply: NativeTanh4D;
     Digest: '291AF532AC06126AEF12C8940A78FB9EAAD181A8A74F906E5BCCCB4A174FAD6D'),
    (Name: 'QuatPow'; DE: 4; Apply: NativeQuatPow;
     Digest: '59304D2E755EE101A06BA8DE4708088AC23E72D82E2618753D4BB4C5DC08B239'),
    (Name: '_coordvspow'; DE: 4; Apply: Nativecoordvspow;
     Digest: '3CE4F01D8D517493A8A3A0A0D800D7A9AEEC48CCFD2D4E8C2A5A0A290BCFF9CA'),
    (Name: 'QuadrayBrot'; DE: 4; Apply: NativeQuadrayBrot;
     Digest: '8D9BCFA73C34AFA2F6B30BC5DF3FCBEDB63192E7C8DAF2B71FCEE4130ACBBCC7'),
    (Name: 'Beth1241'; DE: 4; Apply: NativeBeth1241;
     Digest: '8DEDADEF6DDAFB8476CE9FAEA4E937FD7224AF9339B97264C611B6912B3CEF5B'),
    (Name: 'Beth2422'; DE: 4; Apply: NativeBeth2422;
     Digest: '1633CA68F2859D6FA09BDAB6D8D000B0DAFE08A64924B48B1C9E9255FFF35490'),
    (Name: 'Beth1661dual'; DE: 4; Apply: NativeBeth1661dual;
     Digest: '8A1123B687915B62DEB5C7E796822E9B7836F47EB2FE86AC564171746D2E2AFF'),
    (Name: 'ABoxMod2'; DE: 2; Apply: NativeABoxMod2;
     Digest: 'ED3EA4B01D74391CE1B7D1E169349310A27FE0C4D359933C22980B7A7516CA4C'),
    (Name: 'AmazingBox2'; DE: 2; Apply: NativeAmazingBox2;
     Digest: '55D09AD6DA56C9EFE1A91082C7FE38707FB8DEC3009A067F62452CFCD79D3177'),
    (Name: 'Mandalay-KIFS'; DE: 2; Apply: NativeMandalayKIFS;
     Digest: '8EF891D6E04A5C4FE8F843CF43F943F3F93ED730F75E1E13DBFA958A32B1E106'),
    (Name: 'ABoxPlatinum'; DE: 2; Apply: NativeABoxPlatinum;
     Digest: 'D4BF2E1502D7635BD603E81FA7F4298E8008A9B4E93A170B50EC06E5429C1D8A'),
    (Name: '_AmazingBoxSSE2'; DE: 11; Apply: NativeAmazingBoxSSE2;
     Digest: 'D990F5246B5B303F2F69BCBD59D31615A21C230980AF75C75B6345EE59BC7329'),
    (Name: 'ABoxVaryScale'; DE: 11; Apply: NativeABoxVaryScale;
     Digest: '1D60D2F9245126A8211F43E825FFD9BCAA3D4BF8FC7CB30E8EDE7BB581266491'),
    (Name: 'ABoxVS_icen2'; DE: 11; Apply: NativeABoxVSicen2;
     Digest: '50AF7CE30B60B370F86FE2970E07D4639A4C47EB6B4A9FEBEB9EC3108A7AB244'),
    (Name: 'ABoxVSWavy'; DE: 11; Apply: NativeABoxVSWavy;
     Digest: '10D7354EC50139B6D600EA35D8B1EF2867800CE279E208A5B9CBF2BBE61BE3F4'),
    (Name: 'ABoxVS_icen1'; DE: 11; Apply: NativeABoxVSicen1;
     Digest: '4E9D930BD83D272703529AA14BD2B10EAD18876AF41A1DC285CE9ABD632D5BD3'),
    (Name: 'ATetraVS2'; DE: 11; Apply: NativeATetraVS2;
     Digest: '7D710A17A3342A9329206C799BC00246E23AB3C61AF430D74EE443A32562079D'),
    (Name: 'ASurfSmoothFold'; DE: 11; Apply: NativeASurfSmoothFold;
     Digest: '62C836092AF68DA0EA2EB846E3ED2E8B2D06055D77F01D2E078AA778A7403252'),
    (Name: '_CondItcountR'; DE: -1; Apply: NativeCondItcountR;
     Digest: 'B8FCA542273C174AC174EDCA02C5032C432819E8EFAB4ED69A342B8C9CCF15F6'),
    (Name: '_CondItcountSwitch'; DE: -1; Apply: NativeCondItcountSwitch;
     Digest: '3D2A1142AD0194EAE076008A228BF69078BFB8EBF19CA378C6CE69F85C2A019A'),
    (Name: '_CondItcountSwX2'; DE: -1; Apply: NativeCondItcountSwX2;
     Digest: '3E73F819807D3353A75F4D972A3AEBF0F7B5CF133AF44C60E95DBEF45F7F939B'),
    (Name: '_CondLyapunov'; DE: -1; Apply: NativeCondLyapunov;
     Digest: '623E217119DC686C18901E5488B4E3A83F538298BF0EE9F83B8C904CBB991430'),
    (Name: '_CondLyapunovEx'; DE: -1; Apply: NativeCondLyapunovEx;
     Digest: '94A523E4C96926A684F5D957087060A56DA3F452F2AC2A14C73312514DFE59A7'),
    (Name: 'ABoxMod4d'; DE: 5; Apply: NativeABoxMod4d;
     Digest: '98374C8EAF64078C6872B6B46E1C07F234511A16CDD42E11A45587612B45096E'),
    (Name: 'ABoxVaryScale4d'; DE: 5; Apply: NativeABoxVaryScale4d;
     Digest: '6902245FF21C9AB4DDEE1E3681FED14052C869A8C6B8F4990FB740E8408A0C09'),
    (Name: 'Sierpinski4'; DE: 6; Apply: NativeSierpinski4;
     Digest: '458CEA5F2DDBCE637AF2CA6558BAFA20FCA89E25910142AA248B4938FB1FCBEF'),
    (Name: 'Menger4'; DE: 6; Apply: NativeMenger4;
     Digest: '449188C44037CCA4B150AF0ADF24592761311FA17B41735E567ACEA0DA5A6237'),
    (Name: 'Octahedron4'; DE: 6; Apply: NativeOctahedron4;
     Digest: '3653DFB9FFC6B66F99444204F3725E9C6B4FB5DA3E9E5FC3F23E41772CA58548'),
    (Name: 'HalfOct4a'; DE: 6; Apply: NativeHalfOct4a;
     Digest: 'ADF0CA5F71737492FF7AE5EA21E57EA07637FD44CEEA4794FA7D4C190A9D3A16'),
    (Name: 'HalfOct4b'; DE: 6; Apply: NativeHalfOct4b;
     Digest: '4FA9A8C8342BF6BA36EA870892AB8173CE010BB7B7CBA672D8CBA65CFE1C0291'),
    (Name: 'Menger4ex'; DE: 6; Apply: NativeMenger4ex;
     Digest: 'AD26EBB9F8F3466B12DF84762101EEE5B37DCD04BBDF70C2E9F779ACC8D649EA'),
    (Name: 'HalfOctIFS'; DE: 2; Apply: NativeHalfOctIFS;
     Digest: 'B96077C7A0CE291ABA52493681EAD7D4771563C05FF5DC8D5B137A690E5537AF'),
    (Name: 'Sierpinski3'; DE: 2; Apply: NativeSierpinski3;
     Digest: 'E8D02C59F5A6E65D8DD30736E9A4A213BA1CBE238B26CF784357862B30B8A4BF'),
    (Name: 'OctaFullIFS'; DE: 2; Apply: NativeOctaFullIFS;
     Digest: '6F3B3B40BB5DB11D69756ECF6441936AA3AE6F27C3A6DFDFDB58B160047ED97A'),
    (Name: 'MengerKoch'; DE: 2; Apply: NativeMengerKoch;
     Digest: 'B0DD48C9CF013B3A6B830FDB09373B53E104F595421D0A0D5741ACCB32E7052E'),
    (Name: 'JCube3'; DE: 2; Apply: NativeJCube3;
     Digest: '8BF77532CD52576E1A7D0C7EE98B8E96FBE3CA6C886DFB1944D435ED2D4F0501'),
    (Name: 'CrossBiFold'; DE: 2; Apply: NativeCrossBiFold;
     Digest: 'B074DC838895BEFBAF2AD48A4CB52300E2E0C7D941C104D2FE6A3EF8EA5FBEF9'),
    (Name: 'OctKoch'; DE: 2; Apply: NativeOctKoch;
     Digest: '17622613FEDE6BA2BCEB67A026AE413A3BBD482E02E86C34F7E80E08827864A7'),
    (Name: 'SierpinskiFull'; DE: 2; Apply: NativeSierpinskiFull;
     Digest: 'AA8B1F1F8974A8FE1935D26C1098493DFDAB0266E659C6FFCD4C2CD9895B4364'),
    (Name: 'MengerSmt'; DE: 2; Apply: NativeMengerSmt;
     Digest: '7E2BAC73FD752B5F997CC6932DB1F76764B6B7CAB6784C1AAFB38C8809BC41F9'),
    (Name: 'DodecahedronIFSex'; DE: 2; Apply: NativeDodecahedronIFSex;
     Digest: '06428D3AB975DD203CD812C1E3EC245F73B9A3416E1EC4A0AA37200E1EE49506'),
    (Name: 'discoballIFS'; DE: 20; Apply: NativediscoballIFS;
     Digest: 'F34D095ECB396DF0F4929301E809131A0E71DF91CA54FE5C740108DA10A702D4'),
    (Name: 'foldcut8-IFS'; DE: 20; Apply: Nativefoldcut8IFS;
     Digest: 'D04581AAC87D22BE924A3078A41476E2F0B8C49DF910EA11179141FC5453BE13'),
    (Name: 'heartKluchIFS'; DE: 20; Apply: NativeheartKluchIFS;
     Digest: '6497270D69CE5FEABFE02F677BF3806957B8A83ED0B013200673029F6FC8ABD7'),
    (Name: 'tetratubeIFS'; DE: 20; Apply: NativetetratubeIFS;
     Digest: '960EC52475F18FB7677A1607FB47E8CE6DD183DCF131F7E02E0B2DEACBA2DE67'),
    (Name: 'foldcut12-IFS'; DE: 20; Apply: Nativefoldcut12IFS;
     Digest: '871DA41658E9B3EE8FD7EF25641A95A587A84CE34C6B3E71FD467C807A0A0C01'),
    (Name: 'Seashell'; DE: 20; Apply: NativeSeashell;
     Digest: '7EF4D0879C66D8EDE4DDDD2B7FED19776A07E020ACDBE9969F3540C2D4EFB468'),
    (Name: 'dodecatubeIFS'; DE: 20; Apply: NativedodecatubeIFS;
     Digest: '337CAD6AAE72E85001EC9FF31ADADB2AE6E5E4202C085FAF08047CAFE42DF9B7'),
    (Name: 'NewFoldCutIFS'; DE: 20; Apply: NativeNewFoldCutIFS;
     Digest: '2DF1AA3FE7DAD4D4E2E153489960AE9D14254CAF7A9274E024EE4AD5D377FEDC'),
    (Name: 'helistairsIFS'; DE: 20; Apply: NativehelistairsIFS;
     Digest: 'EBCE09BE81C6CD6F1136DB34F8C6E8F0E134D93BB4F5BEA3D313FD401C0A6A01'),
    (Name: 'RoomDoorsIFS'; DE: 20; Apply: NativeRoomDoorsIFS;
     Digest: 'C33227480934951857681E03E47C8C5E957E6128570C21DE0B31761275EA4876'),
    (Name: 'RandCubesIFS'; DE: 20; Apply: NativeRandCubesIFS;
     Digest: '59AF8F13B1E1F7F4A4A48AD77418B2106FE8D3BD251B21F4450AA838A8F82658'),
    (Name: 'SphereHeightMap'; DE: 20; Apply: NativeSphereHeightMap;
     Digest: '0F2D8CE50C9224C97E27C0458FBB0D9DA4BA25B3573C36BB2CC2FFE7C7A0DA2D'),
    (Name: 'CylinderHeightMap'; DE: 20; Apply: NativeCylinderHeightMap;
     Digest: '4039B011B736AA3FDD192AB8BECD17C4BFCB609251DB0F4AD7E9BAD3491B0B57'),
    (Name: 'CylinderHMVoid'; DE: 20; Apply: NativeCylinderHMVoid;
     Digest: '3F165F2EE84B20C10034DF3498112223FD0A6E388DFF4D28C43647652126BD58'),
    (Name: 'TorusHMVoid'; DE: 20; Apply: NativeTorusHMVoid;
     Digest: 'FBC626DFF80F63FEFF04F80E9C50BE50D72ECF7C3508183F60C8ABA0B7AE847E'),
    (Name: 'HeightMap2IFS'; DE: 20; Apply: NativeHeightMap2IFS;
     Digest: '3409D6A8484419F7976FD201F602EC19E12E779F416EF5F2B60F74C7FC7CFC7D'),
    (Name: 'SphereHMVoid'; DE: 20; Apply: NativeSphereHMVoid;
     Digest: '21907A43B70F731949AF0DC2324A47177E014F488E3EA3991548C39E982662D7'),
    (Name: 'transform2IFS'; DE: 21; Apply: Nativetransform2IFS;
     Digest: '9B4F0A56E86AE8A8FBB3AD947E0D940440FAAD98279540A43CE8FC5EAE2A4A85'),
    (Name: 'tilingbrickIFS'; DE: 21; Apply: NativetilingbrickIFS;
     Digest: '3A0F0AEDFE07B18B78C55B680F419B98A2E0FA1E2E285E97CEC9C13B714CE2C6'),
    (Name: 'Menger1-IFS'; DE: 21; Apply: NativeMenger1IFS;
     Digest: 'F523981E6F7CA14A01B30CB75A8B2922B4488C5B750EC9AD067A3F8B44325FE6'),
    (Name: 'foldingoctIFS'; DE: 21; Apply: NativefoldingoctIFS;
     Digest: '7AC3774B5810BA52C77A364740137E18F9481F29FA731D53B0D3178D0F05BC00'),
    (Name: 'trans-qIFS'; DE: 21; Apply: NativetransqIFS;
     Digest: 'C381177011A2C96A3E99C3B89D30A09A3C8E4D07694D2E62F856A8708BE1E5D4'),
    (Name: 'PolyFoldEx-symIFS'; DE: 21; Apply: NativePolyFoldExsymIFS;
     Digest: '01198591DF6A480167C18C14A8EC2FF89F343D17FA49622A2AB40ECE4FFAED2D'),
    (Name: 'Apollo3D-IFS'; DE: 21; Apply: NativeApollo3DIFS;
     Digest: '72F82A6A0E80CDEBC2929914BC07FA76A1F0DC128A821569575E1273E206E05E'),
    (Name: 'foldinginfyIFS'; DE: 21; Apply: NativefoldinginfyIFS;
     Digest: 'F19EB824A17627170657D5FE0C116470D0BEDBE81DEB8906549F6857C0CD0F77'),
    (Name: 'tilingbrick2IFS'; DE: 21; Apply: Nativetilingbrick2IFS;
     Digest: 'EEA6FDB85D1F8FD2CADDC100C2549C90805EBC5708CF2770B6A21551F96E24FE'),
    (Name: 'PolyFoldIFS'; DE: 21; Apply: NativePolyFoldIFS;
     Digest: '7DD9C0268039A400C6C83A2FE6A21A6DE6D4C6A6D4EACBA1AC792DEB66CDF97A'),
    (Name: 'transLogSpIFS'; DE: 21; Apply: NativetransLogSpIFS;
     Digest: '86E8A3D008E4DB1E243BB2954B42D5F08E86DBF0735FEFED28CD9C7D3D690D6F'),
    (Name: 'PolyFoldExIFS'; DE: 21; Apply: NativePolyFoldExIFS;
     Digest: 'EABD36057809D31EDCA8989E0D09961824F2481B7FAD29D1B1327213D1FF7E65'),
    (Name: '_SphereFolding2'; DE: -1; Apply: NativeSphereFolding2;
     Digest: '0FD3C5DD6512B6A3BF5AACA32573BAE63CD88F1B3CDB3170582D2E0124562E28'),
    (Name: '_BPolygonFromCircle'; DE: -1; Apply: NativeBPolygonFromCircle;
     Digest: '8E1B1C57E58C0D6925C2605F0C6F2884D154E0EADEC4ED81931AA50C3383FFBC'),
    (Name: '_BPolygonToCircle'; DE: -1; Apply: NativeBPolygonToCircle;
     Digest: '8F57CAB55FE0A9C37ABFFD4938E01055A660C5954C9BA4D1F1C42472806B8488'),
    (Name: 'KaliDucks'; DE: 0; Apply: NativeKaliDucks;
     Digest: '3401A80759C8898D33646B1E76CDE0EBAC9752E228D9BD31A680D702D25B6043'),
    (Name: '_hopalong'; DE: -1; Apply: Nativehopalong;
     Digest: '66B24DA27564FC7CCBAB8FB406F3DBF06B32469EA8E9B537B7BF072C6278F366'),
    (Name: '_hopalm1'; DE: -1; Apply: Nativehopalm1;
     Digest: '0D64C389D9A535ED4DB00459313FDEBC72D2181DE7E9287F4E95318966111A94'),
    (Name: '_hopalm2'; DE: -1; Apply: Nativehopalm2;
     Digest: 'A879F9831838C68B014544B599EB3FFCC79B425BBFC037D12E94D8F28D901ADC'),
    (Name: '_BSkewXmaxV1'; DE: -1; Apply: NativeBSkewXmaxV1;
     Digest: '52DAD108E7D6A946924826927EDB558835A621932E2B8CD2B52DCD9532A62669'),
    (Name: '_SinApprox'; DE: -1; Apply: NativeSinApprox;
     Digest: 'D212FF92219356D5E7F06691117C3B027051B9574E3C235772ABB01AB679FFC7'),
    (Name: '_PlusSinApp'; DE: -1; Apply: NativePlusSinApp;
     Digest: '1B74A1B0F2278B801E2FF9D5E8516577AF3D1B8AE295CAA1BEA0DD57BA577E88'),
    (Name: '_ngon2'; DE: -1; Apply: Nativengon2;
     Digest: '2C08334AA77D12F13F9EF6834A07CB8B69E741EEB66E30EC8A8003C5F5EEC921'),
    (Name: '_BenesiSpheric'; DE: -1; Apply: NativeBenesiSpheric;
     Digest: '9DEE43049F7C189FAF4901876A9FEA8D3CB422C0C340339E3EB871C7A23EE0A6'),
    (Name: '_BenesiUnSpheric'; DE: -1; Apply: NativeBenesiUnSpheric;
     Digest: '81D1137909CFAA4DAAB7A3F49A307DE3CBB601B7B62BEC96CCA5FE364C0612AF'),
    (Name: '_sphereinv'; DE: 1; Apply: Nativesphereinv;
     Digest: '5F6F9ADD479B391848CEA837FD58EA7163416AD8161EBF9D70F161428EC9944A'),
    (Name: '_BPolyhedronFromSphere'; DE: -1; Apply: NativeBPolyhedronFromSphere;
     Digest: 'FA1D46D55324029C4CAF97CAFF31418C7AC094577A13F40E1EDAE622078D832C'),
    (Name: '_BPolyhedronToSphere'; DE: -1; Apply: NativeBPolyhedronToSphere;
     Digest: '0881AA1B191FDF28C2B8B9D6CD8CFF5F0A673BA3BDB34E6835935FC9BB54D023'),
    (Name: '_boxtiling'; DE: -1; Apply: Nativeboxtiling;
     Digest: 'C80AABD7E838192CE1162927311FE2AE8790D034C85E91F7DFBDA6461EA2F72B'),
    (Name: '_cylripple'; DE: 0; Apply: Nativecylripple;
     Digest: 'B1511B4FE99CC99D402A3EDAFF571DEB07EFA0A00AB957C3239C0242BEA4AFEF'),
    (Name: '_invbisp'; DE: -1; Apply: Nativeinvbisp;
     Digest: '1C82C52D96794FFEDF6CF59C37B1B9F8E84B1B5FE82BE552B0484539921101F3'),
    (Name: '_invtorical'; DE: -1; Apply: Nativeinvtorical;
     Digest: 'E0669C01331D96705128D8D796CFE669F720BB1807BA42F8D96998343F80892A'),
    (Name: '_DonutTransform'; DE: -1; Apply: NativeDonutTransform;
     Digest: '0056A4F689BB48AF0941801B1F6B7A9115F34E921E634F0D90BC6AF4CF36772D'),
    (Name: 'QCylIFS'; DE: 20; Apply: NativeQCylIFS;
     Digest: 'C69C2F517DD986A048D939043601C6F5455237F00FA6A18656490745EE2DE15D'),
    (Name: 'wavespIFS'; DE: 20; Apply: NativewavespIFS;
     Digest: '5A7A433B1D33B93BC6867D78907726FF5EA47D1B9C802D9E9C366A5890FFA8D0'),
    (Name: 'waveIFS'; DE: 20; Apply: NativewaveIFS;
     Digest: '4BEB11CE63C744779E5D64FD7A728888D65D6C44F8DAA40F819CD494ED9A460A'),
    (Name: 'sliceIFS'; DE: 20; Apply: NativesliceIFS;
     Digest: '4A71D4916D5782B3A725822AAE0278783D7E8BA50D22934E60FFBA6472E7A118'),
    (Name: 'ScarabIFS'; DE: 20; Apply: NativeScarabIFS;
     Digest: 'AF4B55B226F77ECA20429EF73BB196CC3462559340A1B6D1CBD7D3C6BA829CA4'),
    (Name: 'DecoCubeIFS'; DE: 20; Apply: NativeDecoCubeIFS;
     Digest: 'CC808E2037DD7BFC381D503185A8D4DBFEBB279D286A0F7A75E21A294C4F438B'),
    (Name: 'QuadricsIFS'; DE: 20; Apply: NativeQuadricsIFS;
     Digest: 'F34F217F9F4CC492153A8BDE2CE85B3C1261A625176286A85A9312693830D392'),
    (Name: 'PenN-gonIFS'; DE: 20; Apply: NativePenNgonIFS;
     Digest: 'EE726EA3C4B088BAA92C49FFEA6E1CAB3A3064A8AAF569852FD7B19D1D977B41'),
    (Name: 'RiemSqrtIFS'; DE: 20; Apply: NativeRiemSqrtIFS;
     Digest: 'F1E9998F286DAD5EC3520BFA8C7A39B97D422F4C843BE060725576FEC6204773'),
    (Name: 'KleinBagelIFS'; DE: 20; Apply: NativeKleinBagelIFS;
     Digest: '692B39121FA6374AF878A682A95AFE3C541893D71F5843D43F07F821E247B6C6'),
    (Name: 'toupieIFS'; DE: 20; Apply: NativetoupieIFS;
     Digest: 'FF98D773477599110607038EE8E7A212F1B6F582F7FAFF37B7F1C957B6CD9F6D'),
    (Name: 'gumdropIFS'; DE: 20; Apply: NativegumdropIFS;
     Digest: '48945B33D51F2984A4F0CFF062320A657AE95B51409505845D692773ECFB027B'),
    (Name: 'gyroidIFS'; DE: 20; Apply: NativegyroidIFS;
     Digest: '76DE850D99B35060C80709BBD70FEC08F62198D643594351683E440E04BCD59E'),
    (Name: 'MitreIFS'; DE: 20; Apply: NativeMitreIFS;
     Digest: '29F97F2658769CAC5EAA6587A60B1450F25ED5BE79BD9A18146A436D7F1315BE'),
    (Name: 'DevilIFS'; DE: 20; Apply: NativeDevilIFS;
     Digest: 'ABB943A23061330C150A09FCF7C159FE2588FC38E34245DCCB1831D708C4D8DE'),
    (Name: 'CitrusIFS'; DE: 20; Apply: NativeCitrusIFS;
     Digest: 'ADD98313DF96788ECD3FBA7D83192E9C919E1E4B31025224CEFF33E3E04009CE'),
    (Name: 'borgIFS'; DE: 20; Apply: NativeborgIFS;
     Digest: 'E8F6AD1EFB3F955DFC7D777ED43B8179878629934476958F900F1307C46B76CE'),
    (Name: 'lidinoidIFS'; DE: 20; Apply: NativelidinoidIFS;
     Digest: '486E4F6A8514ABFF521DB8CB6C33AB48F4DCEFD1527D7D929BF3A1EE803C8955'),
    (Name: 'schwartzIFS'; DE: 20; Apply: NativeschwartzIFS;
     Digest: 'C7CF6CAFBB789F18E9917D81D2E5049A75078D7872101DE3BD5FC347591A3E8D'),
    (Name: 'LimpetIFS'; DE: 20; Apply: NativeLimpetIFS;
     Digest: 'F70070B83D5C8EB2E1BD6FE4BE56B7ED000CF15EF72905FF7DC93FF9C4C818C2'),
    (Name: 'ScherkFS'; DE: 20; Apply: NativeScherkFS;
     Digest: 'B84B1B7436355092F848E3D7B92D3295C762D8A7081DB99E3271B582142F07BE'),
    (Name: 'greekIFS'; DE: 20; Apply: NativegreekIFS;
     Digest: 'D47F68C2B7567F6BE1897784368848D15D337DCFA28677FB0AE9A69E300EFAA5'),
    (Name: 'roomclrIFS'; DE: 20; Apply: NativeroomclrIFS;
     Digest: 'B238FE0C22A998DFCD2B0007A79FA10B0A152EE3937A90C0DC7E2BC1CB112BD9'),
    (Name: 'gearIFS'; DE: 20; Apply: NativegearIFS;
     Digest: '699DC0644ECE014BA0EBEA80FD5B48793242DDBCFC5202190E81AA44F37997D2'),
    (Name: 'gear2IFS'; DE: 20; Apply: Nativegear2IFS;
     Digest: 'F1EF0AB6E542897FB5262375A75A782F7AB63B2BD4785A29BA556E2D1D2C0EF0'),
    (Name: 'pyramIFS'; DE: 20; Apply: NativepyramIFS;
     Digest: 'A3C81D7D11E588A2D60BC0C2DCD53F0360AA8E54980A6295C7CB370361D4B271'),
    (Name: 'UmbrellaIFS'; DE: 20; Apply: NativeUmbrellaIFS;
     Digest: '0BF363940D19CA37E976AD722FA352A6AEEDE084F400F3F6D55A97D2AEA3710D'),
    (Name: 'PSphereIFS'; DE: 20; Apply: NativePSphereIFS;
     Digest: '9A236EA975EA5FE02ADEB7C6E97E0B65709EBE562CC2FF807CC82DBB8997E8B6'),
    (Name: 'tritgridIFS'; DE: 20; Apply: NativetritgridIFS;
     Digest: '99A22A71BF80B10DD14C8C0AD2939A892B10F7162871F746999C01562C0D2253'),
    (Name: 'sliceExIFS'; DE: 20; Apply: NativesliceExIFS;
     Digest: '87DA7739F05D42221237B0EB068BC30A64D63295E57F53332B6226B3311F1D72'),
    (Name: 'KleinBotTIFS'; DE: 20; Apply: NativeKleinBotTIFS;
     Digest: '6880BCC8A37D719A61D1FF453CDE3D26368A9B05AEEAC0CAAC2C47D2709ED24E'),
    (Name: 'loxodromeIFS'; DE: 20; Apply: NativeloxodromeIFS;
     Digest: 'B843800588B558E17292A2A7840FF146D072F8A23DA57BC791847C65B34D6980'),
    (Name: 'loxodrome2IFS'; DE: 20; Apply: Nativeloxodrome2IFS;
     Digest: 'CBB9A6529C4A7ECD73BAE1A3C2789691EDE87B8FECE232FC474EDEB622A66CA3'),
    (Name: 'trifoliumIFS'; DE: 20; Apply: NativetrifoliumIFS;
     Digest: 'BC234DD93C8B6C003830BF38E35AFCE6A24F3A436BA6671CE39551F62DA9233D'),
    (Name: 'YinYangIFS'; DE: 20; Apply: NativeYinYangIFS;
     Digest: '32C89B29A189723EB13B4D76E6B30C1880EF5E267239F9BFFA51D0C1095C96D1'),
    (Name: 'diniIFS'; DE: 20; Apply: NativediniIFS;
     Digest: '65AC21D193E52C91C21862F0E15904FA4C597262A7CBF6BC344E3B2334F8CB2C'),
    (Name: 'tritgrid2IFS'; DE: 20; Apply: Nativetritgrid2IFS;
     Digest: 'A3B7165916C975DE6A8B888DEAEABD8909E9C1A9239FEC5269F00860D84B34AA'),
    (Name: 'hextgridIFS'; DE: 20; Apply: NativehextgridIFS;
     Digest: '513E868FB2407DE72AD2C89D93B64E2582225A9ECE4F1EAC983294C7156F619F'),
    (Name: 'hextgrid3IFS'; DE: 20; Apply: Nativehextgrid3IFS;
     Digest: '8459D3086EB82AA0316DA1C8B476C8F04623E2C17CCC1D728C43F867937ED79A'),
    (Name: 'hexgridIFS'; DE: 20; Apply: NativehexgridIFS;
     Digest: '775022621D9041B487934D345C132A76BE175D8A4F2874AED4A8C1EE4B1193C1'),
    (Name: 'hextgrid4IFS'; DE: 20; Apply: Nativehextgrid4IFS;
     Digest: '89880BD719384E8CC849B88314C1A8B5EF8FCC93A086A02A03610A1D2126F78E'),
    (Name: 'cayleySurfIFS'; DE: 20; Apply: NativecayleySurfIFS;
     Digest: '9F6370E964E2BFB2359B77E59189CEAA8F36341B96CB403DC760B1AE6E37A893'),
    (Name: 'WeirdCubeIFS'; DE: 20; Apply: NativeWeirdCubeIFS;
     Digest: '6D88E84261E10796BA0521DFA4733B5B8CB8703F342133D0ECB6803FCF9230B6'),
    (Name: 'NewMengerIFS'; DE: 20; Apply: NativeNewMengerIFS;
     Digest: '55AFCC9623938A4D6E9DC9AB1F33D0C0D1DC64259B35EDEB14267D3A09B29BB8'),
    (Name: 'NewMenger2IFS'; DE: 20; Apply: NativeNewMenger2IFS;
     Digest: 'A0C40432E9DC8908E38D4C95993096FB18D86803888C4F8466B16DE9A1610F85'),
    (Name: 'Knots2IFS'; DE: 20; Apply: NativeKnots2IFS;
     Digest: 'B476421954EA052B524BE0985B2E87E4CFD50E388BCE521742BD8F3CD98A32A1'),
    (Name: 'gnarlyIFS'; DE: 20; Apply: NativegnarlyIFS;
     Digest: '3B7F31338B1C506513862497B72C9F5C424B90FCE9DC653A926A93CDFC38735F'),
    (Name: 'gnarly3IFS'; DE: 20; Apply: Nativegnarly3IFS;
     Digest: '188B698C5070A1E1DB8216039E005528E1BEFA209A107888D0F1568081E49A54'),
    (Name: 'ducksIFS'; DE: 20; Apply: NativeducksIFS;
     Digest: '0A2D0E8B106E30CE039AA8A0734C758432EB0377E3CED0F0D2EFF4C5DD1B584A'),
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

{$IFDEF MB3D_GNJ}
{$I lib/gnj/NativeGnj.inc}

// Three Gannjondal names each have two published files. The preliminary
// name lookup only determines eligibility. Loading requires an exact hash.
function FindGnj(const Name, Digest: String): PNativeFormula;
var I: Integer;
begin
  for I := Low(GnjStock) to High(GnjStock) do
    if SameText(Name, GnjStock[I].Name) and
       ((Digest = '') or (Digest = GnjStock[I].Digest)) then Exit(@GnjStock[I]);
  Result := nil;
end;
{$ENDIF}

{$IFDEF MB3D_COMMUNITY}
{$I lib/community/NativeCommunity.inc}
{$I NativeCommunityMath.inc}

function FindCommunityMath(const Name, Digest: String): PNativeFormula;
var I: Integer;
begin
  for I := Low(ExtraMath) to High(ExtraMath) do
    if SameText(Name, ExtraMath[I].Name) and
       ((Digest = '') or (Digest = ExtraMath[I].Digest)) then Exit(@ExtraMath[I]);
  Result := nil;
end;

function FindCommunity(const Name, Digest: String): PNativeFormula;
var I: Integer;
begin
  for I := Low(CommunityStock) to High(CommunityStock) do
    if SameText(Name, CommunityStock[I].Name) and
       ((Digest = '') or (Digest = CommunityStock[I].Digest)) then Exit(@CommunityStock[I]);
  Result := FindCommunityMath(Name, Digest);
end;
{$ENDIF}

function FindStock(const Name: String): PNativeFormula;
var I: Integer;
begin
  for I := Low(Stock) to High(Stock) do
    if SameText(Name, Stock[I].Name) then Exit(@Stock[I]);
  for I := Low(SourceStock) to High(SourceStock) do
    if SameText(Name, SourceStock[I].Name) then Exit(@SourceStock[I]);
  for I := Low(StockExpressions) to High(StockExpressions) do
    if SameText(Name, StockExpressions[I].Name) then Exit(@StockExpressions[I]);
  for I := Low(DiagnosticStock) to High(DiagnosticStock) do
    if SameText(Name, DiagnosticStock[I].Name) then Exit(@DiagnosticStock[I]);
  {$IFDEF MB3D_GNJ}
  Result := FindGnj(Name, '');
  {$ELSE}
  Result := nil;
  {$ENDIF}
  {$IFDEF MB3D_COMMUNITY}
  if Result = nil then Result := FindCommunity(Name, '');
  {$ENDIF}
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
  Size, Limit: Int64;
  Digest: String;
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
      Limit := 8192;
      {$IFDEF MB3D_GNJ}
      if (Size > Limit) and (FindGnj(Entry^.Name, '') <> nil) then Limit := 16384;
      {$ENDIF}
      {$IFDEF MB3D_COMMUNITY}
      // The 1.99.37 RiemPowRadial source is over 9 KiB, even when
      // MB3D_GNJ is disabled. Nine binary originals need up to 25 KiB.
      if Size > Limit then
      begin
        if FindCommunityMath(Entry^.Name, '') = Entry then Limit := 32768
        else if FindCommunity(Entry^.Name, '') = Entry then Limit := 16384;
      end;
      {$ENDIF}
      if (Size < 1) or (Size > Limit) then Exit;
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
  Digest := StockDigest(Body);
  if Digest = '' then Exit;
  if Digest = Entry^.Digest then Exit(Entry);
  {$IFDEF MB3D_GNJ}
  Result := FindGnj(Entry^.Name, Digest);
  {$ENDIF}
  {$IFDEF MB3D_COMMUNITY}
  if Result = nil then Result := FindCommunity(Entry^.Name, Digest);
  {$ENDIF}
end;

end.
