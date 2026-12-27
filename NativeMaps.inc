// The stock formulas call one of the two typed map samplers installed by
// InitIterationState. Keep the unfolded vector separate from the sample.
procedure PlaneHeightMap(X, Y, Z: Double; It: TPIteration3D; Inverted: Boolean);
var
  P: Pointer;
  Ext: TPIteration3Dext;
  U, V, H, Offset, Scale, Factor, Radius2, Expansion: Double;
  Pos, Sample: TVec3D;

  function Channel(Distance: PtrUInt): Double; inline;
  var Index: Integer;
  begin
    Index := OptionI(P, Distance) and 3;
    // The fourth entry in the original stack buffer is the rotated height.
    if Index = 3 then Result := H else Result := Sample[Index];
  end;

begin
  P := It^.PVar;
  Ext := ExtIteration(It);
  U := X;
  V := Y;
  H := Z;
  Factor := 1;
  Expansion := 1;
  if Inverted then
  begin
    Radius2 := Sqr(U) + Sqr(V) + Sqr(H);
    if Radius2 < 2.2250738585072014e-308 then
    begin
      // The Win32 formula applies the reciprocal in x87 registers
      // before rounding a separate copy for the distance division.
      // Carry a power of two through rotation to avoid 0 * infinity
      // for a finite nonzero vector, even when its square underflows.
      Expansion := 4.1495155688809929585e180; // 2^600
      U := U * Expansion;
      V := V * Expansion;
      H := H * Expansion;
      Radius2 := Sqr(U) + Sqr(V) + Sqr(H);
    end;
    Factor := 1 / Radius2;
    if (Expansion = 1) and not (Factor > PDouble(P)[0]) then
      Factor := PDouble(P)[OptionI(P, 92) and 1];
    U := U * Factor;
    V := V * Factor;
    H := H * Factor;
  end;
  RotateStock(U, V, H, P, 40);
  if Expansion <> 1 then
  begin
    Factor := Factor * Expansion * Expansion;
    // An unrepresentable height is outside any finite map range.
    // The original divides the wide numerator by a stored infinity.
    if IsInfinite(H * Expansion) then
    begin
      It^.Rout := -H / Factor;
      Exit;
    end;
    H := H * Expansion;
  end;
  Offset := OptionS(P, 24);
  Scale := OptionS(P, 36);
  // Away from the height range no map lookup or trap update is needed.
  // Inversion at the origin also takes this branch (x87 unordered).
  if IsNan(H) or (Abs(Scale) + Ext^.Rold < Abs(H + Offset - Scale * 0.5)) then
  begin
    It^.Rout := (Scale * 0.5 - Offset - H) / Factor;
    Exit;
  end;
  Pos[0] := U * OptionS(P, 28) * Expansion - OptionS(P, 16);
  Pos[1] := V * OptionS(P, 32) * Expansion - OptionS(P, 20);
  Pos[2] := 0;
  Sample := Ext^.PMapFunc2(@Pos, OptionI(P, 12){$IFNDEF CPUI386}, Ext^.FormulaMaps{$ENDIF});
  It^.Rout := (Channel(76) * Scale - Offset - H) / Factor;
  It^.Dfree1 := (Channel(80) + OptionS(P, 84)) * OptionS(P, 88);
end;

procedure NativeHeightMapIFS(var X, Y, Z, W: Double; It: TPIteration3D);
begin
  PlaneHeightMap(X, Y, Z, It, False);
end;

procedure NativeHeightMap2IFS(var X, Y, Z, W: Double; It: TPIteration3D);
begin
  PlaneHeightMap(X, Y, Z, It, True);
end;

// The five curved surfaces share the origin, orientation, map and trap
// slots. Some of them store the distance in a Single before the lookup.
type TMapSurface = (msSphere, msSphereShell, msCylinder, msConeShell, msTorusShell);

procedure CurvedHeightMap(X, Y, Z: Double; It: TPIteration3D; Kind: TMapSurface);
var
  P: Pointer;
  Ext: TPIteration3Dext;
  K: PDouble;
  U, V, H, A, B, Height, Radius, Limit, D, Mix, Delta: Double;
  SavedRadius, SavedDistance: Single;
  Pos, Sample: TVec3D;

  function Channel(At: PtrUInt): Double; inline;
  var I: Integer;
  begin
    I := OptionI(P, At) and 3;
    if I = 3 then Result := D else Result := Sample[I];
  end;

begin
  P := It^.PVar;
  K := P;
  Ext := ExtIteration(It);
  U := X - OptionS(P, 20);
  V := Y - OptionS(P, 24);
  H := Z - OptionS(P, 28);
  RotateStock(U, V, H, P, 44);
  A := OptionS(P, 32);
  B := OptionS(P, 36);
  Height := OptionS(P, 40);
  Limit := Abs(Height);
  if Kind in [msSphere, msSphereShell] then
  begin
    U := U * A;
    V := V * B;
    D := Sqrt(Sqr(H) + Sqr(V) + Sqr(U)) - 1;
    Limit := Limit + Ext^.Rold;
    if Kind = msSphereShell then Limit := Limit + K[1];
    if not (Limit >= Abs(D)) then
    begin
      if Kind = msSphereShell then D := Abs(D);
      It^.Rout := D;
      Exit;
    end;
    if Kind = msSphereShell then
    begin
      Mix := OptionD(P, 96);
      Radius := ShapeMax(Abs(H), ShapeMax(Abs(V), Abs(U)));
      D := (Radius - 1) * Mix + (1 - Mix) * D;
    end;
    Pos[0] := U;
    Pos[1] := V;
    Pos[2] := H;
    Sample := Ext^.PMapFunc(@Pos, OptionI(P, 12){$IFNDEF CPUI386}, Ext^.FormulaMaps{$ENDIF});
    D := D - (Channel(16) - OptionD(P, 8)) * Height;
    if Kind = msSphereShell then D := Abs(D) - K[0];
  end
  else
  begin
    Radius := Sqrt(Sqr(V) + Sqr(U));
    if Kind = msTorusShell then
    begin
      Radius := Radius - A;
      D := Sqrt(Sqr(Radius) + Sqr(H)) - B;
      Limit := Limit + K[1] + K[1];
    end
    else
    begin
      if Kind = msConeShell then Radius := Radius + H * OptionS(P, 92);
      SavedRadius := Radius;
      D := ShapeMax(Abs(H) - A, Radius - B);
    end;
    if not (Limit >= Abs(D)) then
    begin
      if Kind <> msCylinder then D := Abs(D);
      It^.Rout := D;
      Exit;
    end;
    SavedDistance := D;
    Pos[0] := StockAngle(U, V) * K[0];
    if Kind = msTorusShell then Pos[1] := StockAngle(Radius, H) * K[0]
    else Pos[1] := H * K[0] / B;
    Pos[2] := 0;
    Sample := Ext^.PMapFunc2(@Pos, OptionI(P, 12){$IFNDEF CPUI386}, Ext^.FormulaMaps{$ENDIF});
    Delta := (Channel(16) - OptionD(P, 8)) * Height;
    if Kind <> msTorusShell then Delta := Delta * SavedRadius;
    D := SavedDistance - Delta;
    if Kind <> msCylinder then D := Abs(D) - K[1];
  end;
  It^.Rout := D;
  It^.Dfree1 := (Channel(80) + OptionS(P, 84)) * OptionS(P, 88);
end;

procedure NativeSphereHeightMap(var X, Y, Z, W: Double; It: TPIteration3D);
begin
  CurvedHeightMap(X, Y, Z, It, msSphere);
end;

procedure NativeSphereHMVoid(var X, Y, Z, W: Double; It: TPIteration3D);
begin
  CurvedHeightMap(X, Y, Z, It, msSphereShell);
end;

procedure NativeCylinderHeightMap(var X, Y, Z, W: Double; It: TPIteration3D);
begin
  CurvedHeightMap(X, Y, Z, It, msCylinder);
end;

procedure NativeCylinderHMVoid(var X, Y, Z, W: Double; It: TPIteration3D);
begin
  CurvedHeightMap(X, Y, Z, It, msConeShell);
end;

procedure NativeTorusHMVoid(var X, Y, Z, W: Double; It: TPIteration3D);
begin
  CurvedHeightMap(X, Y, Z, It, msTorusShell);
end;

procedure NativeMapTranslate(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Pos, Sample: TVec3D;
begin
  P := It^.PVar;
  Pos[0] := X;
  Pos[1] := Y;
  Pos[2] := Z;
  with ExtIteration(It)^ do
    Sample := PMapFunc(@Pos, OptionI(P, 12){$IFNDEF CPUI386}, FormulaMaps{$ENDIF});
  X := X + (Sample[0] + OptionS(P, 16)) * OptionS(P, 28);
  Y := Y + (Sample[1] + OptionS(P, 20)) * OptionS(P, 32);
  Z := Z + (Sample[2] + OptionS(P, 24)) * OptionS(P, 36);
end;

procedure NativeABoxMapSFold(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Pos, Sample: TVec3D;
  Fold, Offset, Scale, R, M: Double;
begin
  P := It^.PVar;
  Fold := OptionD(P, 40);
  Pos[0] := Abs(X + Fold) - (Abs(X - Fold) + X);
  Pos[1] := Abs(Y + Fold) - (Abs(Y - Fold) + Y);
  Pos[2] := Abs(Z + Fold) - (Abs(Z - Fold) + Z);
  with ExtIteration(It)^ do
    Sample := PMapFunc(@Pos, OptionI(P, 44){$IFNDEF CPUI386}, FormulaMaps{$ENDIF});
  Offset := OptionS(P, 48);
  Scale := OptionS(P, 52);
  R := Sqr((Sample[0] + Offset) * Scale + Pos[0]) +
       Sqr((Sample[1] + Offset) * Scale + Pos[1]) +
       Sqr((Sample[2] + Offset) * Scale + Pos[2]);
  M := SurfMultiplier(P, R, OptionD(P, 16));
  X := Pos[0] * M + It^.J1;
  Y := Pos[1] * M + It^.J2;
  Z := Pos[2] * M + It^.J3;
  W := W * M;
end;
