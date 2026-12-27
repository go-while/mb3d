procedure NativeFlipXZc(var x, y, z, w: Double; It: TPIteration3D);
begin
  if OptionI(It^.PVar, 12) <> 0 then SwapTransformValues(It^.J1, It^.J3);
  SwapTransformValues(x, z);
end;

procedure NativeFlipYZc(var x, y, z, w: Double; It: TPIteration3D);
begin
  if OptionI(It^.PVar, 12) <> 0 then SwapTransformValues(It^.J2, It^.J3);
  SwapTransformValues(y, z);
end;

procedure NativereciprocalY2(var x, y, z, w: Double; It: TPIteration3D);
begin
  y := OperatorReciprocal(y, It^.PVar, False);
end;

procedure NativereciprocalZ2(var x, y, z, w: Double; It: TPIteration3D);
begin
  z := OperatorReciprocal(z, It^.PVar, False);
end;

// DReci2 stores the original limit followed by its clamped reciprocal.
function AxisReciprocal(V: Double; P: Pointer): Double; inline;
begin
  Result := -(1 / (Abs(V) + OptionD(P, 16))) + OptionD(P, 24);
  if PInt64(@V)^ < 0 then Result := -Result;
end;

procedure NativereciprocalX3(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := AxisReciprocal(x, It^.PVar);
end;

procedure NativereciprocalY3(var x, y, z, w: Double; It: TPIteration3D);
begin
  y := AxisReciprocal(y, It^.PVar);
end;

procedure NativereciprocalZ3(var x, y, z, w: Double; It: TPIteration3D);
begin
  z := AxisReciprocal(z, It^.PVar);
end;

procedure NativereciprocalZ3b(var x, y, z, w: Double; It: TPIteration3D);
begin
  z := OperatorReciprocal(z, It^.PVar, True);
end;

// Keep the Win32 worker's exponent range until the final store. Even a
// subnormal orbit can give a normal logarithm or square root after scaling.
{$push}
{$asmmode intel}
function AxisLog(V: Double; P: Pointer): Double;
var
  SavedCW, TargetCW: Word;
  SignCopy, Value: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r10,P
    fld V; fmul qword ptr [r10-32]; fadd qword ptr [r10-16]
    fst SignCopy
    fabs; fld qword ptr [r10-24]; fabs; faddp
    fld qword ptr [r10-40]; fxch st(1); fyl2x
    fstp Value
    fnclex; fldcw SavedCW
  end ['r10'];
  if PInt64(@SignCopy)^ < 0 then Result := -Value else Result := Value;
end;

procedure NativeLogX(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := AxisLog(x, It^.PVar);
end;

procedure NativeLogY(var x, y, z, w: Double; It: TPIteration3D);
begin
  y := AxisLog(y, It^.PVar);
end;

procedure NativeLogZ(var x, y, z, w: Double; It: TPIteration3D);
begin
  z := AxisLog(z, It^.PVar);
end;

// The supplied _SinhX uses the signed log above. Only Y and Z use
// log2(A + sqrt(A*A + 1)), with a shift applied to the result.
function AxisSinh(V: Double; P: Pointer): Double;
var
  SavedCW, TargetCW: Word;
  Value: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r10,P
    fld V; fmul qword ptr [r10-32]; fadd qword ptr [r10-16]
    fld st(0); fmul st(0),st(0); fld1; faddp; fsqrt; faddp
    fld qword ptr [r10-40]; fxch st(1); fyl2x
    fsub qword ptr [r10-24]
    fstp Value
    fnclex; fldcw SavedCW
  end ['r10'];
  Result := Value;
end;

procedure NativeSinhY(var x, y, z, w: Double; It: TPIteration3D);
begin
  y := AxisSinh(y, It^.PVar);
end;

procedure NativeSinhZ(var x, y, z, w: Double; It: TPIteration3D);
begin
  z := AxisSinh(z, It^.PVar);
end;

function AxisRoot(V: Double; P: Pointer): Double;
var
  SavedCW, TargetCW: Word;
  Value: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r10,P
    fld V; fmul qword ptr [r10-32]; fadd qword ptr [r10-16]
    ftst; fnstsw ax
    fabs; fsqrt
    test ah,1
    jz @positive
    fchs
  @positive:
    fdiv qword ptr [r10-40]; fadd qword ptr [r10-24]
    fstp Value
    fnclex; fldcw SavedCW
  end ['r10','rax'];
  Result := Value;
end;

procedure NativeHopSqrtX(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := AxisRoot(x, It^.PVar);
end;

procedure NativeHopSqrtY(var x, y, z, w: Double; It: TPIteration3D);
begin
  y := AxisRoot(y, It^.PVar);
end;

procedure NativeHopSqrtZ(var x, y, z, w: Double; It: TPIteration3D);
begin
  z := AxisRoot(z, It^.PVar);
end;

// The negative branch multiplies the original signed input by fixSq-A.
// Its zero has a sign that the next reciprocal transform observes.
function AxisSquare(V: Double; P: Pointer): Double;
var
  SavedCW, TargetCW: Word;
  Value: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r10,P
    fld V; fmul qword ptr [r10-32]; fadd qword ptr [r10-16]
    ftst; fnstsw ax; fld st(0)
    test ah,1
    jz @positive
    fchs; fadd qword ptr [r10-24]
    jmp @product
  @positive:
    fsub qword ptr [r10-24]
  @product:
    fmulp; fdiv qword ptr [r10-40]; fsub qword ptr [r10-16]
    fstp Value
    fnclex; fldcw SavedCW
  end ['r10','rax'];
  Result := Value;
end;
{$pop}

procedure NativeNeoSqrX(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := AxisSquare(x, It^.PVar);
end;

procedure NativeNeoSqrY(var x, y, z, w: Double; It: TPIteration3D);
begin
  y := AxisSquare(y, It^.PVar);
end;

procedure NativeNeoSqrZ(var x, y, z, w: Double; It: TPIteration3D);
begin
  z := AxisSquare(z, It^.PVar);
end;

procedure NativeCelticMode(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A: Double;
begin
  P := It^.PVar;
  A := It^.J1 * OptionD(P, 16);
  x := Abs(x + A) - A + x * OptionD(P, 24);
  if OptionD(P, 32) <> 0 then
    z := Abs(z + It^.J3 * OptionD(P, 32)) - It^.J3 * OptionD(P, 40);
end;

procedure Nativeskew(var x, y, z, w: Double; It: TPIteration3D);
var
  Limit, Factor, D: Double;
begin
  Limit := OptionD(It^.PVar, 16);
  Factor := OptionD(It^.PVar, 24);
  D := Min(Min(Limit - z * Factor, Limit - y * Factor), Limit - x * Factor);
  D := D + Abs(D);
  x := x - D;
  y := y - D;
  z := z - D;
end;

procedure Nativejuliax2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Offset: Integer;
begin
  P := It^.PVar;
  if x < 0 then
  begin
    x := x + OptionD(P, 16);
    Offset := 24;
  end
  else
  begin
    x := x - OptionD(P, 16);
    Offset := 48;
  end;
  It^.J1 := OptionD(P, Offset);
  It^.J2 := OptionD(P, Offset + 8);
  It^.J3 := OptionD(P, Offset + 16);
end;

procedure NativePartlyJulia(var x, y, z, w: Double; It: TPIteration3D);

  procedure SetOutside(C: Double; var J: Double; Offset: Integer);
  begin
    if (C > OptionD(It^.PVar, Offset)) or (C <= OptionD(It^.PVar, Offset + 8)) then
      J := C + OptionD(It^.PVar, Offset + 16);
  end;

begin
  SetOutside(It^.C1, It^.J1, 16);
  SetOutside(It^.C2, It^.J2, 40);
  SetOutside(It^.C3, It^.J3, 64);
end;

procedure NativeMaxClipping(var x, y, z, w: Double; It: TPIteration3D);
var P: Pointer;
begin
  P := It^.PVar;
  if x > OptionD(P, 16) then x := OptionD(P, 16);
  if y > OptionD(P, 24) then y := OptionD(P, 24);
  if z > OptionD(P, 32) then z := OptionD(P, 32);
end;
