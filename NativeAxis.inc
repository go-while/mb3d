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

function AxisLog(V: Double; P: Pointer): Double;
var A: Double;
begin
  A := V * OptionD(P, 32) + OptionD(P, 16);
  Result := OptionD(P, 40) * Math.Log2(Abs(A) + Abs(OptionD(P, 24)));
  if PInt64(@A)^ < 0 then Result := -Result;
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
var A: Double;
begin
  A := V * OptionD(P, 32) + OptionD(P, 16);
  Result := OptionD(P, 40) * Math.Log2(A + Sqrt(Sqr(A) + 1)) - OptionD(P, 24);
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
var A: Double;
begin
  A := V * OptionD(P, 32) + OptionD(P, 16);
  Result := Sqrt(Abs(A));
  if A < 0 then Result := -Result;
  Result := Result / OptionD(P, 40) + OptionD(P, 24);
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

function AxisSquare(V: Double; P: Pointer): Double;
var A: Double;
begin
  A := V * OptionD(P, 32) + OptionD(P, 16);
  Result := Abs(A) * (A - OptionD(P, 24)) / OptionD(P, 40) - OptionD(P, 16);
end;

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
