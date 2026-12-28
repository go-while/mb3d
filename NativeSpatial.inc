{$push}
{$asmmode intel}
procedure NativeBStellahedronFSphere(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
  Edge1, Period1, Edge2, Period2, Ratio1, Ratio2: Double;
  SavedScale, SavedY, SavedZ: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z

    // Double the live quotient, then reload the saved edge for each
    // cosine pair. Only the denominator is stored before division.
    fld qword ptr [r10]; fdiv qword ptr [r10-16]
    fst Edge1; fadd st(0),st(0); fstp Period1
    fld Edge1; fmul qword ptr [r10+8]
    fld st(0); fsub qword ptr [r10-32]; fcos; fstp Ratio1
    fcos; fdiv Ratio1; fstp Ratio1
    fld qword ptr [r10]; fdiv qword ptr [r10-24]
    fst Edge2; fadd st(0),st(0); fstp Period2
    fld Edge2; fmul qword ptr [r10+8]
    fld st(0); fsub qword ptr [r10-40]; fcos; fstp Ratio2
    fcos; fdiv Ratio2; fstp Ratio2

    // Stop on less, equal or unordered. Preserve FPATAN through the
    // first comparison and every subtraction through the next one.
    fld qword ptr [r8]; fld qword ptr [rdx]; fpatan; fabs
    fcom Edge1; fnstsw ax; test ah,$41; jnz @Cos1
    fld Period1; ftst; fnstsw ax; test ah,$41; jnz @BadPeriod
    fxch st(1); mov r9d,4096
  @Fold1:
    fsub st(0),st(1)
    fcom Edge1; fnstsw ax; test ah,$41; jnz @Drop1
    dec r9d; jnz @Fold1
    // A very small period can stall repeated subtraction. The nearest
    // remainder is in the same centered sector, up to rounding and sign.
  @Remainder1:
    fprem1; fnstsw ax; test ah,$04; jnz @Remainder1
  @Drop1:
    fstp st(1)
  @Cos1:
    fabs; fsub qword ptr [r10-32]; fcos; fmul Ratio1
    // Y uses the live scale, Z the rounded scale. Square both products
    // before popping them, but use the saved Doubles for the final fold.
    fst SavedScale; fmul qword ptr [rdx]; fst SavedY; fmul st(0),st(0)
    fld SavedScale; fmul qword ptr [r8]; fst SavedZ; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt

    fld qword ptr [rcx]; fpatan; fabs
    fcom Edge2; fnstsw ax; test ah,$41; jnz @Cos2
    fld Period2; ftst; fnstsw ax; test ah,$41; jnz @BadPeriod
    fxch st(1); mov r9d,4096
  @Fold2:
    fsub st(0),st(1)
    fcom Edge2; fnstsw ax; test ah,$41; jnz @Drop2
    dec r9d; jnz @Fold2
  @Remainder2:
    fprem1; fnstsw ax; test ah,$04; jnz @Remainder2
  @Drop2:
    fstp st(1)
  @Cos2:
    fabs; fsub qword ptr [r10-40]; fcos; fmul Ratio2
    fld st(0); fld st(0)
    fmul SavedY; fstp qword ptr [rdx]
    fmul SavedZ; fstp qword ptr [r8]
    fmul qword ptr [rcx]; fstp qword ptr [rcx]
    jmp @Restore
  @BadPeriod:
    // The original loop cannot advance. Discard period and angle.
    fstp st(0); fstp st(0); fldz; fdiv st(0),st(0)
    fst qword ptr [rdx]; fst qword ptr [r8]; fstp qword ptr [rcx]
  @Restore:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;
{$pop}

procedure NativeFoldingIcosa(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  A, B, C, Dot: Extended;
  I: Integer;
begin
  K := PDouble(It^.PVar);
  A := x;
  B := y;
  C := z;
  PolyRotate(A, B, C, It^.PVar, 12);
  A := Abs(A);
  B := Abs(B);
  C := Abs(C);
  for I := 1 to 3 do
  begin
    Dot := A * K[0] + B * K[1] + C * K[2];
    if not (Dot >= 0) then
    begin
      Dot := Dot + Dot;
      A := A - K[0] * Dot;
      B := B - K[1] * Dot;
      C := C - K[2] * Dot;
    end;
    B := Abs(B);
    C := Abs(C);
  end;
  x := A;
  y := B;
  z := C;
end;

procedure NativeFoldingInfy(var x, y, z, w: Double; It: TPIteration3D);

  procedure Fold(var Axis: Double; Edge: Extended);
  var
    Period, D, N: Extended;
  begin
    if (Edge = 0) or IsNaN(Edge) then Exit;
    Period := Edge + Edge;
    Period := Period + Period;
    N := Axis / Period;
    // FRNDINT has no integer overflow and preserves the sign of zero.
    if Abs(N) < 9223372036854775808.0 then
    begin
      D := Round(N);
      if D = 0 then D := N * 0.0;
      N := D;
    end;
    D := Axis - N * Period;
    Axis := -D + (Abs(D + Edge) - Abs(D - Edge));
  end;

begin
  Fold(w, OptionD(It^.PVar, 40));
  Fold(z, OptionD(It^.PVar, 32));
  Fold(y, OptionD(It^.PVar, 24));
  Fold(x, OptionD(It^.PVar, 16));
end;

procedure SpatialKamtor(var x, y, z: Double; P: Pointer; Cut: Boolean);
var
  XX, YY, XY, Radius, T, S, U, V: Extended;

  function Polynomial(Offset: PtrUInt): Extended;
  begin
    Result := Extended(x) * OptionD(P, Offset) + Extended(y) * OptionD(P, Offset + 8)
      + XX * OptionD(P, Offset + 16) + YY * OptionD(P, Offset + 24)
      + XY * OptionD(P, Offset + 32) + Radius * OptionD(P, Offset + 40);
  end;

begin
  XX := Sqr(Extended(x));
  YY := Sqr(Extended(y));
  Radius := Sqrt(XX + YY);
  z := Radius * OptionD(P, 24) + Extended(z) * OptionD(P, 16);
  T := z;
  if Cut then
  begin
    if not (Abs(T) < PDouble(P)[1]) then
    begin
      y := PDouble(P)[0];
      x := PDouble(P)[0];
      Exit;
    end;
  end
  else if not (Abs(T) < 1) then T := 1 / T;
  S := Sqrt(-Sqr(T) + 1);
  XY := Extended(x) * y;
  U := Polynomial(32);
  V := Polynomial(80);
  // In both binaries the first sum goes to X and uses T for polynomial 1.
  y := U * S + V * T;
  x := U * T + V * S;
end;

procedure Nativekamtor(var x, y, z, w: Double; It: TPIteration3D);
begin
  SpatialKamtor(x, y, z, It^.PVar, False);
end;

procedure Nativekamtorcut(var x, y, z, w: Double; It: TPIteration3D);
begin
  SpatialKamtor(x, y, z, It^.PVar, True);
end;

procedure NativeFoldingCTetra3d(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;

  procedure Fold(var A, B, C: Double);
  begin
    if OptionI(P, 12) <> 0 then
    begin
      SierpFold(A, B);
      SierpFold(A, C);
      SierpFold(B, C);
      if OptionI(P, 16) = 0 then Exit;
    end;
    // Disabling the first half jumps directly to the second half.
    if Extended(A) - B <= 0 then ExchangeStockAxes(A, B);
    if Extended(A) - C <= 0 then ExchangeStockAxes(A, C);
    if Extended(B) - C <= 0 then ExchangeStockAxes(B, C);
  end;

begin
  P := It^.PVar;
  Fold(It^.J1, It^.J2, It^.J3);
  if OptionI(P, 20) <> 0 then Fold(x, y, z);
end;

type
  TSpatialPlane = (spSingle, spDouble, spTetra);

procedure SpatialFold45(var x, y, z: Double; P: Pointer; Kind: TSpatialPlane);
var
  SX, SY, SZ, K, H, D: Extended;
  PreRotate: Boolean;
begin
  SX := 1;
  SY := 1;
  SZ := 1;
  if Kind <> spTetra then
  begin
    if OptionI(P, 24) <> 0 then SX := -1;
    if OptionI(P, 28) <> 0 then SY := -1;
    if OptionI(P, 32) <> 0 then SZ := -1;
  end;
  H := PDouble(P)^;
  if Kind = spSingle then PreRotate := OptionI(P, 36) <> 0
  else PreRotate := OptionI(P, 20) <> 0;
  if PreRotate then
  begin
    if Kind = spTetra then D := -((Extended(x) + y + z) * H)
    else D := (-SX * x - SY * y - SZ * z) * H;
    x := -(x + SX * D);
    y := -(y + SY * D);
    z := -(z + SZ * D);
  end;
  K := OptionD(P, 16);
  if Kind = spDouble then K := Abs(K);
  D := SX * x + SY * y + SZ * z - K;
  if Kind = spDouble then
  begin
    if not (D >= 0) then
    begin
      D := (D + K) + (K + OptionD(P, 40));
      if D > 0 then Exit;
    end;
  end
  else if (Kind = spSingle) and (OptionI(P, 20) <> 0) then
  begin
    if not (-D >= 0) then Exit;
  end
  else if not (D >= 0) then Exit;
  D := D * H;
  x := x - SX * D;
  y := y - SY * D;
  z := z - SZ * D;
end;

procedure NativeFold45single(var x, y, z, w: Double; It: TPIteration3D);
begin
  SpatialFold45(x, y, z, It^.PVar, spSingle);
end;

procedure NativeFold45double(var x, y, z, w: Double; It: TPIteration3D);
begin
  SpatialFold45(x, y, z, It^.PVar, spDouble);
end;

procedure NativeFoldingTetraKaleid(var x, y, z, w: Double; It: TPIteration3D);
var
  FoldXY, FoldXZ, FoldZY: Boolean;

  procedure ReflectPair(var A, B: Double);
  var
    T: Double;
  begin
    T := -A;
    A := -B;
    B := T;
  end;

begin
  FoldXY := Extended(x) + y <= 0;
  if FoldXY then ReflectPair(x, y);
  FoldXZ := Extended(x) + z <= 0;
  if FoldXZ then ReflectPair(x, z);
  FoldZY := Extended(z) + y <= 0;
  if FoldZY then ReflectPair(z, y);
  SpatialFold45(x, y, z, It^.PVar, spTetra);
  if OptionI(It^.PVar, 24) <> 0 then
  begin
    // The stock undo branches skip pairs that were reflected on entry.
    if not FoldZY then ReflectPair(z, y);
    if not FoldXZ then ReflectPair(x, z);
    if not FoldXY then ReflectPair(x, y);
  end;
end;
