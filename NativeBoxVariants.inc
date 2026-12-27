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

procedure NativeABoxPlatinumB(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Flags: Integer;
  A, B, C, DX, DY, DZ, Fold, Scale, R: Extended;

  function FoldAxis(V: Extended): Extended;
  begin
    Result := Abs(V + Fold) - (Abs(V - Fold) + V);
  end;

  function AngledFold(V, Other, Vertical: Extended; AngleAt: PtrUInt): Extended;
  var
    SinXY, CosXY, SinZ, CosZ, Along: Extended;
    Projected, SavedZ, SavedXY: Double;
  begin
    SinXY := OptionD(P, AngleAt);
    CosXY := OptionD(P, AngleAt + 8);
    SinZ := OptionD(P, AngleAt + 16);
    CosZ := OptionD(P, AngleAt + 24);
    Projected := V * CosZ - Vertical * SinZ;
    SavedZ := V * SinZ + Vertical * CosZ;
    Along := Projected * CosXY - Other * SinXY;
    SavedXY := Projected * SinXY + Other * CosXY;
    // Both projections after the fold use subtraction in the stock code.
    Along := FoldAxis(Along) * CosXY - SavedXY * SinXY;
    Result := Along * CosZ - SavedZ * SinZ;
  end;

begin
  P := It^.PVar;
  Fold := OptionD(P, 40);
  A := AngledFold(x, y, z, 116);
  B := AngledFold(y, x, z, 148);
  C := FoldAxis(z);
  Flags := OptionI(P, 176);
  if (Flags and 4) <> 0 then C := Abs(C);
  if (Flags and 2) <> 0 then B := Abs(B);
  if (Flags and 1) <> 0 then A := Abs(A);
  DX := OptionD(P, 84);
  DY := OptionD(P, 92);
  DZ := OptionD(P, 100);
  C := C + DZ;
  B := B + DY;
  A := A + DX;
  Scale := OptionD(P, 16);
  R := (Sqr(C) + Sqr(B) + Sqr(A)) * OptionD(P, 108);
  ScaleBoxVariant(A, B, C, w, P, Scale, R);
  C := C - DZ * Scale;
  B := B - DY * Scale;
  A := A - DX * Scale;
  PolyRotate(A, B, C, P, 44);
  z := C + It^.J3;
  y := B + It^.J2;
  x := A + It^.J1;
end;

procedure NativeASurfMod1(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Fold, R: Extended;

  function FoldAxis(V, Offset: Extended): Extended;
  begin
    Result := -Abs(Abs(V + Offset) - Fold) + Fold - Abs(Offset);
  end;

begin
  P := It^.PVar;
  SurfVaryScale(It, 48);
  Fold := OptionD(P, 40);
  A := FoldAxis(x, OptionD(P, 56));
  B := FoldAxis(y, OptionD(P, 64));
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
