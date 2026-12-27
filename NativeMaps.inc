// The stock formulas call one of the two typed map samplers installed by
// InitIterationState. Keep the unfolded vector separate from the sample.
procedure NativeHeightMapIFS(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Ext: TPIteration3Dext;
  U, V, H, Offset, Scale: Double;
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
  RotateStock(U, V, H, P, 40);
  Offset := OptionS(P, 24);
  Scale := OptionS(P, 36);
  // Away from the height range no map lookup or trap update is needed.
  if Abs(Scale) + Ext^.Rold < Abs(H + Offset - Scale * 0.5) then
  begin
    It^.Rout := Scale * 0.5 - Offset - H;
    Exit;
  end;
  Pos[0] := U * OptionS(P, 28) - OptionS(P, 16);
  Pos[1] := V * OptionS(P, 32) - OptionS(P, 20);
  Pos[2] := 0;
  Sample := Ext^.PMapFunc2(@Pos, OptionI(P, 12){$IFNDEF CPUI386}, Ext^.FormulaMaps{$ENDIF});
  It^.Rout := Channel(76) * Scale - Offset - H;
  It^.Dfree1 := (Channel(80) + OptionS(P, 84)) * OptionS(P, 88);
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
