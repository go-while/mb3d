unit IterationState;

{$mode delphi}

interface

uses TypeDefinitions, Math3D;

procedure InitIterationState(MCT: PMCTparameter; It: TPIteration3Dext;
  SphereMap, XYMap: TLMSfunction);
function LightRow(Base: TPsiLight5; Row, Stride: Integer): TPsiLight5; inline;
function NextRaySeed(Seed: Integer): Integer; inline;
procedure StoreRayDepth(Light: TPsiLight5; MCT: PMCTparameter;
  const ZZ: Double; Roughness: Single);
function SampleIterationMap(X, Y: Double; Map: TPLightMap): TVec3D;

implementation

procedure InitIterationState(MCT: PMCTparameter; It: TPIteration3Dext;
  SphereMap, XYMap: TLMSfunction);
var
  I: Integer;
begin
  // Only install the initial parameters. Ray position and per-sample results
  // belong to the caller. The two records contain native-sized callbacks.
  with MCT^ do
  begin
    It.J1 := dJUx;
    It.J2 := dJUy;
    It.J3 := dJUz;
    It.J4 := dJUw;
    It.Ju1 := dJUx;
    It.Ju2 := dJUy;
    It.Ju3 := dJUz;
    It.Ju4 := dJUw;
    It.PVar := pAl16vars;
    It.SmoothItD := sPlaceholder;
    It.Rout := sPlaceholder2;
    It.ItResultI := iPlaceHolder;
    It.MaxIt := iMaxIt;
    It.RStop := dRStop;
    for I := Low(fHybrid) to High(fHybrid) do
    begin
      It.nHybrid[I] := nHybrid[I];
      It.fHPVar[I] := fHPVar[I];
      It.fHybrid[I] := fHybrid[I];
      It.fHln[I] := fHln[I];
      It.pInitialization[I] := pInitialization[I];
    end;
    It.CalcSIT := bCalcSIT;
    It.bFree := bFree;
    It.EndTo := wEndTo;
    It.DoJulia := bDoJulia;
    It.LNRStop := dLNRStop;
    It.DEoption := DEoption;
    It.iRepeatFrom := RepeatFrom1;
    It.iStartFrom := StartFrom1;
    It.SMatrix4 := SMatrix4d;
    if DEoption = 20 then It.RStopD := -1e10;
    It.PMapFunc := SphereMap;
    It.PMapFunc2 := XYMap;
    {$IFNDEF CPUI386}
    It.FormulaMaps := @MCT^.FormulaMaps;
    {$ENDIF}
    It.Deriv1 := 1;
    pIt3Dext := It;
  end;
end;

function LightRow(Base: TPsiLight5; Row, Stride: Integer): TPsiLight5;
begin
  // Promote before multiplying. The offset alone may exceed 2 GiB.
  Result := TPsiLight5(PtrInt(Base) + PtrInt(Row) * Stride);
end;

function NextRaySeed(Seed: Integer): Integer;
begin
  // The generator wraps modulo 2^32, including in range-checked builds.
  Result := Integer(Int64(Seed) * 214013 + 2531011);
end;

procedure StoreRayDepth(Light: TPsiLight5; MCT: PMCTparameter;
  const ZZ: Double; Roughness: Single);
const
  MaxDepth = 32767 * 256;
var
  Depth, Rough: Integer;
  Offset, RoughValue: Double;
begin
  Depth := MaxDepth;
  if ZZ > 0 then
  begin
    Offset := MCT.ZcMul * (Sqrt(ZZ * MCT.Zcorr + 1) - 1);
    if Offset >= MaxDepth then Depth := 0
    else if Offset > 0 then Depth := MaxDepth - Round(Offset);
  end;
  RoughValue := Roughness;
  if RoughValue >= 1 then Rough := 255
  else if RoughValue > 0 then Rough := Round(RoughValue * 255)
  else Rough := 0;
  // The low depth byte shares a word with roughness, above it.
  Light.RoughZposFine := ((Depth and $FF) shl 8) or Rough;
  Light.Zpos := Depth shr 8;
end;

{$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_MAPS)}
{$define MB3D_SSE2_MAPS}
{$push}
{$asmmode intel}
procedure FilterMapRow(Row: PtrInt; Columns: Pointer; Weights, Dest: PSingle;
  BytesPerPixel: Integer); assembler; nostackframe;
asm
  // Win64: RCX is the row, RDX the byte offsets, R8 the normalized
  // weights and R9 the output. Only volatile registers are used.
  mov rax, [rdx]
  mov r10, [rdx+8]
  mov r11, [rdx+16]
  mov rdx, [rdx+24]
  pxor xmm4, xmm4
  movd xmm0, dword ptr [rcx+rax]
  movd xmm1, dword ptr [rcx+r10]
  movd xmm2, dword ptr [rcx+r11]
  movd xmm3, dword ptr [rcx+rdx]
  cmp dword ptr [rsp+40], 6
  je @words
  punpcklbw xmm0, xmm4
  punpcklbw xmm1, xmm4
  punpcklbw xmm2, xmm4
  punpcklbw xmm3, xmm4
  jmp @convert
@words:
  // The last 48-bit pixel has no spare word for an eight-byte load.
  pinsrw xmm0, word ptr [rcx+rax+4], 2
  pinsrw xmm1, word ptr [rcx+r10+4], 2
  pinsrw xmm2, word ptr [rcx+r11+4], 2
  pinsrw xmm3, word ptr [rcx+rdx+4], 2
@convert:
  punpcklwd xmm0, xmm4
  punpcklwd xmm1, xmm4
  punpcklwd xmm2, xmm4
  punpcklwd xmm3, xmm4
  cvtdq2ps xmm0, xmm0
  cvtdq2ps xmm1, xmm1
  cvtdq2ps xmm2, xmm2
  cvtdq2ps xmm3, xmm3
  movups xmm4, [r8]
  movaps xmm5, xmm4
  shufps xmm5, xmm5, $00
  mulps xmm0, xmm5
  movaps xmm5, xmm4
  shufps xmm5, xmm5, $AA
  mulps xmm2, xmm5
  movaps xmm5, xmm4
  shufps xmm5, xmm5, $55
  mulps xmm1, xmm5
  shufps xmm4, xmm4, $FF
  mulps xmm3, xmm4
  addps xmm0, xmm2
  addps xmm1, xmm3
  addps xmm0, xmm1
  shufps xmm0, xmm0, $C6  // BGR to RGB
  movups [r9], xmm0
end;
{$pop}
{$endif}

function SampleIterationMap(X, Y: Double; Map: TPLightMap): TVec3D;
var
  I, J, C, Xi, Yi, Column, BytesPerPixel: Integer;
  Row, Stride: PtrInt;
  Columns: array[0..3] of PtrInt;
  XWeights, YWeights: TSVec;
  Rows: T4SVec;
  {$ifndef MB3D_SSE2_MAPS}
  Pixel: PtrInt;
  Values: T4SVec;
  {$endif}
  Normalize: Single;
  YFactor: array[0..3] of Double;
begin
  // Formula maps use pixel coordinates and wrap both axes. The right-hand
  // padding column repeats column zero. Read BGR bytes or BGR words directly
  // instead of passing four native addresses through the i386 color table.
  with Map^ do
  begin
    if (iLMstart = 0) or (LMWidth <= 0) or (LMHeight <= 0) then
    begin
      ClearDVec(Result);
      Exit;
    end;
    Xi := Trunc(X);
    Yi := Trunc(Y);
    XWeights := MakeSplineCoeff(X - Xi);
    YWeights := MakeSplineCoeff(Y - Yi);
    if iMapType = 1 then BytesPerPixel := 6 else BytesPerPixel := 4;
    // Win32's SSE2 row kernels normalize the weights before multiplying
    // and add the resulting Singles in pairs (0 + 2), (1 + 3).
    if BytesPerPixel = 6 then Normalize := 1 / 65535 else Normalize := s1d255;
    for I := 0 to 3 do
    begin
      XWeights[I] := XWeights[I] * Normalize;
      YFactor[I] := YWeights[I];
    end;
    Stride := (PtrInt(LMWidth) + 1) * BytesPerPixel;
    for I := 0 to 3 do
    begin
      Column := Xi + I - 1;
      if Column < 0 then Inc(Column, LMWidth)
      else if Column > LMWidth then Dec(Column, LMWidth);
      Columns[I] := PtrInt(Column) * BytesPerPixel;
    end;
    Dec(Yi);
    if Yi < 0 then Inc(Yi, LMHeight);
    for J := 0 to 3 do
    begin
      Row := iLMstart + Stride * Yi;
      {$ifdef MB3D_SSE2_MAPS}
      FilterMapRow(Row, @Columns[0], @XWeights[0], @Rows[J,0], BytesPerPixel);
      {$else}
      for I := 0 to 3 do
      begin
        Pixel := Row + Columns[I];
        for C := 0 to 2 do
          if BytesPerPixel = 6 then
            Values[I,C] := PWord(Pixel + 2 * (2 - C))^ * XWeights[I]
          else
            Values[I,C] := PByte(Pixel + 2 - C)^ * XWeights[I];
      end;
      for C := 0 to 2 do
        Rows[J,C] := (Values[0,C] + Values[2,C]) + (Values[1,C] + Values[3,C]);
      {$endif}
      Inc(Yi);
      if Yi = LMHeight then Yi := 0;
    end;
    for C := 0 to 2 do
      Result[C] := Rows[0,C] * YFactor[0] + Rows[1,C] * YFactor[1] +
                   Rows[2,C] * YFactor[2] + Rows[3,C] * YFactor[3];
  end;
end;

end.
