// Keep the multiplier and the three coordinates in Extended until the
// variant's remaining offsets and rotations have been applied.
procedure ScaleBoxVariant(var A, B, C: Extended; var w: Double; P: Pointer;
  Scale, R: Extended); inline;
var
  M: Extended;
begin
  if not (R >= OptionD(P, 32)) then M := OptionD(P, 24)
  else if R <= 1 then M := Scale / R
  else M := Scale;
  w := w * M;
  A := A * M;
  B := B * M;
  C := C * M;
end;

type TPlatinumFold = (bfAmazing2, bfPlatinum, bfPlatinumB);

{$push}
{$asmmode intel}
procedure PlatinumFold(var x, y, z, w: Double; It: TPIteration3D; Kind: TPlatinumFold);
var
  FullPoint, OnlyX: Boolean;
  SavedCW, TargetCW: Word;
  Projected, SavedZ, SavedXY: Double;
begin
  FullPoint := Kind = bfPlatinum;
  OnlyX := Kind = bfAmazing2;
  asm
    // Workers already have 53-bit precision and all exceptions masked.
    fnstcw SavedCW
    cmp SavedCW,$027F
    je @FoldReady
    mov TargetCW,$027F
    fldcw TargetCW
  @FoldReady:
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,w
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    {$ifndef MB3D_GENERIC_PLATINUM}
    // PlatinumB with four identity rotations (e.g. Hydra). Check the
    // variant first since AmazingBox2 packs only two angles.
    cmp FullPoint,0; jne @Rotated
    cmp OnlyX,0; jne @Rotated
    mov rax,[r10-116]; or rax,[r10-132]
    or rax,[r10-148]; or rax,[r10-164]; jnz @Rotated
    mov rax,$3FF0000000000000
    cmp [r10-124],rax; jne @Rotated
    cmp [r10-140],rax; jne @Rotated
    cmp [r10-156],rax; jne @Rotated
    cmp [r10-172],rax; jne @Rotated
    // Zero products can propagate nonfinite inputs across axes.
    mov eax,[rcx+4]; and eax,$7FF00000; cmp eax,$7FF00000; je @Rotated
    mov eax,[rdx+4]; and eax,$7FF00000; cmp eax,$7FF00000; je @Rotated
    mov eax,[r8+4]; and eax,$7FF00000; cmp eax,$7FF00000; je @Rotated
    mov eax,[r10-36]; and eax,$7FF00000; cmp eax,$7FF00000; je @Rotated
    // The projected Doubles are the original coordinates up to the
    // sign of zero. The fold gives +0 for either zero at CW $027F.
    fld qword ptr [rcx]
    fld st(0); fsub qword ptr [r10-40]; fabs; fadd st(0),st(1)
    fxch st(1); fadd qword ptr [r10-40]; fabs; fsubrp st(1),st(0)
    fld qword ptr [rdx]; jmp @FoldY
  @Rotated:
    {$endif}
    lea r11,[r10-116]
    mov eax,2
    fld qword ptr [rcx]; fld qword ptr [rdx]; fld qword ptr [r8]
  @Angle:
    // ST = Z, other, axis. R11 addresses sinXY, cosXY, sinZ, cosZ
    // in descending order. The second pass exchanges X and Y.
    fld st(2); fmul qword ptr [r11-24]
    fld st(1); fmul qword ptr [r11-16]; fsubp
    fxch st(1); fmul qword ptr [r11-24]
    fxch st(3); fmul qword ptr [r11-16]; faddp st(3),st(0)
    cmp FullPoint,0; jne @Whole
    fstp Projected; fxch st(1); fstp SavedZ; fld Projected
    jmp @Planar
  @Whole:
    // Only the first vertical result is spilled by Platinum.
    cmp eax,2; jne @Planar
    fxch st(2); fstp SavedZ; fld SavedZ; fxch st(2)
  @Planar:
    fld st(0); fmul qword ptr [r11-8]
    fld st(2); fmul qword ptr [r11]; fsubp
    fxch st(2); fmul qword ptr [r11-8]
    fxch st(1); fmul qword ptr [r11]; faddp; fxch st(1)
    // Keep the addition inside the subtraction, including at the fold.
    fld st(0); fsub qword ptr [r10-40]; fabs; fadd st(0),st(1)
    fxch st(1); fadd qword ptr [r10-40]; fabs; fsubrp st(1),st(0)
    cmp FullPoint,0; je @AxisOnly

    // Rotate back both planes, leaving Z, axis, other for the next pass.
    fld st(0); fmul qword ptr [r11-8]
    fld st(2); fmul qword ptr [r11]; fsubp
    fld st(0); fmul qword ptr [r11-24]
    fld st(4); fmul qword ptr [r11-16]; fsubp
    fxch st(2); fmul qword ptr [r11]
    fxch st(1); fxch st(3); fmul qword ptr [r11-8]; faddp
    fxch st(2); fmul qword ptr [r11-16]
    fxch st(3); fmul qword ptr [r11-24]; faddp st(3),st(0)
    fxch st(1); fxch st(2)
    sub r11,32; dec eax; jnz @Angle
    jmp @FoldZ

  @AxisOnly:
    fxch st(1); fstp SavedXY
    fmul qword ptr [r11-8]; fld SavedXY; fmul qword ptr [r11]; fsubp
    fmul qword ptr [r11-24]; fld SavedZ; fmul qword ptr [r11-16]; fsubp
    dec eax; jz @LoadZ
    fld qword ptr [rdx]
    cmp OnlyX,0; jne @FoldY
    // PlatinumB uses the original X for the Y fold. Folded X stays below it.
    fld qword ptr [rcx]; fld qword ptr [r8]
    sub r11,32; jmp @Angle
  @FoldY:
    fld st(0); fsub qword ptr [r10-40]; fabs; fadd st(0),st(1)
    fxch st(1); fadd qword ptr [r10-40]; fabs; fsubrp st(1),st(0)
  @LoadZ:
    fld qword ptr [r8]
  @FoldZ:
    fld st(0); fsub qword ptr [r10-40]; fabs; fadd st(0),st(1)
    fxch st(1); fadd qword ptr [r10-40]; fabs; fsubrp st(1),st(0)
    cmp OnlyX,0; jne @Center
    mov eax,[r10-176]
    test eax,4; jz @CheckY
    fabs
  @CheckY:
    test eax,2; jz @CheckX
    fxch st(1); fabs; fxch st(1)
  @CheckX:
    test eax,1; jz @Center
    fxch st(2); fabs; fxch st(2)
  @Center:
    // ST = Z, Y, X. Accumulate in that order before comparing the radius.
    fadd qword ptr [r10-100]
    fld qword ptr [r10-92]; faddp st(2),st(0)
    fld qword ptr [r10-84]; faddp st(3),st(0)
    fld st(0); fmul st(0),st(0)
    fld st(2); fmul st(0),st(0); faddp
    fld st(3); fmul st(0),st(0); faddp
    fmul qword ptr [r10-108]
    fcom qword ptr [r10-32]; fnstsw ax; test ah,1; jz @Outer
    fstp st(0); fld qword ptr [r10-24]; jmp @Scale
  @Outer:
    fld1; fcom st(1); fnstsw ax; test ah,1; jnz @Outside
    fstp st(0); fdivr qword ptr [r10-16]; jmp @Scale
  @Outside:
    fcompp; fld qword ptr [r10-16]
  @Scale:
    fld qword ptr [r9]; fmul st(0),st(1); fstp qword ptr [r9]
    fmul st(3),st(0); fmul st(2),st(0); fmulp
    fld qword ptr [r10-16]
    fld qword ptr [r10-100]; fmul st(0),st(1); fsubp st(2),st(0)
    fld qword ptr [r10-92]; fmul st(0),st(1); fsubp st(3),st(0)
    fmul qword ptr [r10-84]; fsubp st(3),st(0)

    // Single matrix coefficients, X then Y then Z in each dot product.
    fxch st(2)
    fld st(0); fmul dword ptr [r10-68]
    fld st(2); fmul dword ptr [r10-72]; faddp
    fld st(3); fmul dword ptr [r10-76]; faddp
    fld st(1); fmul dword ptr [r10-44]
    fld st(3); fmul dword ptr [r10-48]; faddp
    fld st(4); fmul dword ptr [r10-52]; faddp
    fxch st(2); fmul dword ptr [r10-56]
    fxch st(3); fmul dword ptr [r10-60]; faddp st(3),st(0)
    fxch st(3); fmul dword ptr [r10-64]; faddp st(2),st(0)
    mov rax,It
    fadd qword ptr [rax+TIteration3D.J1]; fstp qword ptr [rcx]
    fadd qword ptr [rax+TIteration3D.J2]; fstp qword ptr [rdx]
    fadd qword ptr [rax+TIteration3D.J3]; fstp qword ptr [r8]
    // Only the masked precision flag may remain set on a worker.
    // Always clear exceptions before restoring a different control word.
    cmp SavedCW,$027F
    jne @FoldRestore
    fnstsw ax
    test al,$5F
    jz @FoldDone
  @FoldRestore:
    fnclex
    fldcw SavedCW
  @FoldDone:
  end ['rax','rcx','rdx','r8','r9','r10','r11'];
end;
{$pop}

procedure NativeABoxPlatinumB(var x, y, z, w: Double; It: TPIteration3D);
begin
  PlatinumFold(x, y, z, w, It, bfPlatinumB);
end;

procedure NativeABoxPlatinum(var x, y, z, w: Double; It: TPIteration3D);
begin
  PlatinumFold(x, y, z, w, It, bfPlatinum);
end;

procedure NativeAmazingBox2(var x, y, z, w: Double; It: TPIteration3D);
begin
  PlatinumFold(x, y, z, w, It, bfAmazing2);
end;

function ASurfMod1Fold(V, Offset, Fold: Extended): Extended; inline;
begin
  Result := -Abs(Abs(V + Offset) - Fold) + Fold - Abs(Offset);
end;

procedure NativeASurfMod1(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Fold, R: Extended;
begin
  P := It^.PVar;
  SurfVaryScale(It, 48);
  Fold := OptionD(P, 40);
  A := ASurfMod1Fold(x, OptionD(P, 56), Fold);
  B := ASurfMod1Fold(y, OptionD(P, 64), Fold);
  C := z;
  R := (Sqr(C) + Sqr(B) + Sqr(A)) * OptionD(P, 72);
  ScaleBoxVariant(A, B, C, w, P, It^.VaryScale, R);
  // The matrix takes Z,Y,X and the Julia X/Y components are exchanged.
  PolyRotate(C, B, A, P, 76);
  z := C + It^.J3;
  y := B + It^.J1;
  x := A + It^.J2;
end;

procedure NativeMandalex(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Fold, R: Extended;

  procedure LinearPull(Limit: Extended);
  var
    Count: Integer;
    Pull: Extended;
  begin
    // The binary counts coordinates strictly inside the limit. A negative
    // limit can still trigger the pull when the selector is zero.
    Count := 0;
    if not (Abs(x) >= Limit) then Inc(Count);
    if not (Abs(y) >= Limit) then Inc(Count);
    if not (Abs(z) >= Limit) then Inc(Count);
    if Count <> (OptionI(P, 104) and 3) then Exit;
    Pull := Limit * OptionD(P, 100);
    if 0 >= x then x := x + Pull else x := x - Pull;
    if 0 >= y then y := y + Pull else y := y - Pull;
    if 0 >= z then z := z + Pull else z := z - Pull;
  end;

  function FoldAxis(V: Extended): Extended;
  begin
    if V >= Fold then Result := -V + (Fold + Fold)
    else if V >= -Fold then Result := V
    else Result := -V - (Fold + Fold);
  end;

begin
  P := It^.PVar;
  LinearPull(OptionD(P, 84));
  A := x;
  B := y;
  C := z;
  PolyRotate(C, B, A, P, 44);
  // Mandalex stores the rotated point as Doubles before folding.
  z := C;
  y := B;
  x := A;
  Fold := OptionD(P, 40);
  A := FoldAxis(x);
  B := FoldAxis(y);
  C := FoldAxis(z);
  PolyRotate(C, B, A, P, 44);
  R := Sqr(C) + Sqr(B) + Sqr(A);
  ScaleBoxVariant(A, B, C, w, P, OptionD(P, 16), R);
  z := C + It^.J3;
  y := B + It^.J2;
  x := A + It^.J1;
  LinearPull(OptionD(P, 92));
end;

procedure NativeMandalayKIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Edge, Limit, Tower, ZTower, R: Extended;
begin
  P := It^.PVar;
  A := Abs(x); B := Abs(y); C := Abs(z);
  PolySortDescending(A, B, C);
  Edge := OptionD(P, 40);
  Limit := A - (Edge + Edge);
  Tower := OptionD(P, 84);
  ZTower := OptionD(P, 92);
  if ZTower > 0 then C := ZTower - Abs(C - ZTower)
  else C := ZTower + C;
  if (Limit > 0) and (B < Limit) then
  begin
    if Tower + B < Limit then
    begin
      A := Edge - Abs(A - Edge) + Tower;
      B := Edge - Abs(Tower - Edge + B);
    end
    else
    begin
      R := A;
      A := -B;
      B := Edge - Abs(R - Edge - Edge - Edge);
    end;
  end
  else
  begin
    A := Edge - Abs(A - Edge);
    B := Edge - Abs(B - Edge);
  end;
  PolyRotate(C, B, A, P, 44);
  R := (Sqr(C) + Sqr(B) + Sqr(A)) * OptionD(P, 100);
  ScaleBoxVariant(A, B, C, w, P, OptionD(P, 16), R);
  x := A + It^.J1;
  y := B + It^.J2;
  z := C + It^.J3;
end;

procedure NativeAmazingBoxSSE2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  R, M, FoldedY2: Double;

  function Fold(V: Double): Double; inline;
  var L: Double;
  begin
    L := Max(V, OptionD(P, 64));
    L := Min(L, OptionD(P, 48));
    Result := L + L - V;
  end;

begin
  P := It^.PVar;
  x := Fold(x); y := Fold(y); z := Fold(z);
  FoldedY2 := Sqr(y);
  R := Sqr(x) + Sqr(z) + FoldedY2;
  M := SurfMultiplier(P, R, OptionD(P, 16));
  x := x * M; y := y * M; z := z * M; w := w * M;
  // ADDSD updates the low lane of XMM1 and keeps the folded Y square.
  StoreFormulaXMM(It, x, y, R, FoldedY2);
end;

procedure NativeABoxMod2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Edge, R: Double;
begin
  P := It^.PVar;
  Edge := OptionD(P, 40);
  x := Abs(x + Edge) - (Abs(x - Edge) + x);
  y := Abs(y + Edge) - (Abs(y - Edge) + y);
  Edge := OptionD(P, 48);
  z := Abs(z + Edge) - (Abs(z - Edge) + z);
  R := Abs(z) - OptionD(P, 56);
  if R > 0 then R := Sqr(R) + Sqr(y) + Sqr(x)
  else R := Sqr(y) + Sqr(x);
  SurfApply(x, y, z, w, SurfMultiplier(P, R, OptionD(P, 16)), It);
end;

procedure VaryBoxPoint(var x, y, z: Double; It: TPIteration3D; At: Integer);
var Fold: Double;

  function Axis(V: Double): Double; inline;
  begin
    if V >= Fold then Result := 2 * Fold - V
    else if V < -Fold then Result := -V - 2 * Fold
    else Result := V;
  end;

begin
  SurfVaryScale(It, At + 8);
  Fold := OptionD(It^.PVar, At);
  x := Axis(x);
  y := Axis(y);
  z := Axis(z);
end;

{$push}
{$asmmode intel}
function VaryBoxMultiplier(It: TPIteration3D; R: Double): Double;
var
  SavedCW, TargetCW: Word;
  Powered: Double;
begin
  if not (R > 0) then Exit(OptionD(It^.PVar, 24));
  // FYL2X keeps extra bits until the multiply by the exponent. Likewise
  // F2XM1 must feed the addition of one without a Double store.
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    fldln2; fld R; fyl2x; fmul qword ptr [r10-56]
    fldl2e; fmulp
    fld st(0); frndint; fsub st(1),st(0); fxch st(1)
    f2xm1; fld1; faddp; fscale; fstp st(1); fstp Powered
    fnclex; fldcw SavedCW
  end ['rax','r10'];
  Result := SurfMultiplier(It^.PVar, Powered, It^.VaryScale);
end;
{$pop}

procedure NativeABoxVaryScale(var x, y, z, w: Double; It: TPIteration3D);
var R: Double;
begin
  VaryBoxPoint(x, y, z, It, 40);
  R := Sqr(z) + Sqr(y) + Sqr(x);
  SurfApply(x, y, z, w, VaryBoxMultiplier(It, R), It);
end;

procedure NativeABoxVSicen1(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  R, M, Inner, Outer: Double;
begin
  P := It^.PVar;
  VaryBoxPoint(x, y, z, It, 32);
  // In version 1 the temporary center additions are discarded before
  // the radius sum. The center only enters the final translation.
  R := Sqr(z) + Sqr(y) + Sqr(x);
  Inner := Sqr(OptionD(P, 24));
  Outer := OptionD(P, 48);
  M := It^.VaryScale;
  if Inner >= R then M := M * Outer / Inner
  else if Outer >= R then M := M / (R / Outer);
  w := w * M;
  if OptionI(P, 76) = 0 then
  begin
    x := x * M + It^.J1 - OptionD(P, 56);
    y := y * M + It^.J2 - OptionD(P, 64);
    z := z * M + It^.J3 - OptionD(P, 72);
  end
  else
  begin
    x := x * M - It^.J1 + OptionD(P, 56);
    y := y * M - It^.J2 + OptionD(P, 64);
    z := z * M - It^.J3 + OptionD(P, 72);
  end;
end;

procedure NativeABoxVSicen2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  R, M: Double;
begin
  P := It^.PVar;
  VaryBoxPoint(x, y, z, It, 40);
  if OptionI(P, 84) = 0 then
  begin
    R := (z + OptionD(P, 64)) * z + (y + OptionD(P, 72)) * y + (x + OptionD(P, 80)) * x;
    SurfApply(x, y, z, w, VaryBoxMultiplier(It, R), It);
  end
  else
  begin
    // The third term reads the packed switch at P-88, not J3.
    R := (z + It^.J1) * z + (y + It^.J2) * y + (x + OptionD(P, 88)) * x;
    M := VaryBoxMultiplier(It, R);
    w := w * M;
    x := x * M + OptionD(P, 64);
    y := y * M + OptionD(P, 72);
    z := z * M + OptionD(P, 80);
  end;
end;

procedure NativeABoxVSWavy(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  F, SX, SY, SZ, CX, CY, CZ, R, First, Second: Double;
begin
  P := It^.PVar;
  VaryBoxPoint(x, y, z, It, 40);
  F := OptionD(P, 64);
  SinCosD(x * F, SX, CX);
  SinCosD(y * F, SY, CY);
  SinCosD(z * F, SZ, CZ);
  R := Sqrt(Sqr(z) + Sqr(y) + Sqr(x));
  First := (CX * SY + CY * SZ + CZ * SX) * OptionD(P, 56);
  Second := (CX + CY + CZ) * OptionD(P, 72);
  if OptionI(P, 84) = 1 then R := First + (Second + OptionD(P, 80)) * R
  else R := First + Second + R * OptionD(P, 80);
  SurfApply(x, y, z, w, SurfMultiplier(P, Sqr(R), It^.VaryScale), It);
end;

procedure NativeATetraVS2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Offset, R, M: Double;

  procedure Pair(var A, B: Double); inline;
  var U, V: Double;
  begin
    U := A + Offset; V := B + Offset;
    if U + V > 0 then
    begin
      A := -V - Offset;
      B := -U - Offset;
    end
    else
    begin
      U := U - Offset - Offset;
      V := V - Offset - Offset;
      if U + V <= 0 then
      begin
        A := -V + Offset;
        B := -U + Offset;
      end;
    end;
  end;

begin
  P := It^.PVar;
  SurfVaryScale(It, 48);
  Offset := OptionD(P, 40) * PDouble(P)^;
  Pair(x, y); Pair(x, z); Pair(y, z);
  R := (Sqr(x) + Sqr(y) + Sqr(z)) * OptionD(P, 56);
  M := SurfMultiplier(P, R, It^.VaryScale);
  w := w * M;
  R := x;
  x := z * M + It^.J1;
  y := y * M + It^.J2;
  z := R * M + It^.J3;
end;
