procedure NativeHeightMapLimIFS(var X, Y, Z, W: Double; It: TPIteration3D);
var
  P: Pointer;
  Ext: TPIteration3Dext;
  U, V, H, Edge, Scale, Offset, Midpoint, D: Double;
  Pos, Sample: TVec3D;

  function Channel(Distance: PtrUInt): Double; inline;
  var
    Index: Integer;
  begin
    Index := OptionI(P, Distance) and 3;
    if Index = 3 then Result := H else Result := Sample[Index];
  end;

begin
  P := It^.PVar;
  Ext := ExtIteration(It);
  U := X;
  V := Y;
  H := Z;
  RotateStock(U, V, H, P, 40);
  H := Abs(H);
  Scale := OptionS(P, 36);
  Offset := OptionS(P, 24);
  Midpoint := OptionD(P, 8);
  Edge := Abs(U) - OptionS(P, 16);
  D := Abs(V) - OptionS(P, 20);
  if D >= Edge then Edge := D;
  // Beyond the rectangular footprint the original uses a conservative
  // distance without sampling the map or assigning a new trap value.
  if not ((Edge <= Midpoint) and
      (Abs(Scale) + Ext^.Rold >= H + Offset - Scale * Midpoint)) then
  begin
    if H >= Edge then Edge := H;
    It^.Rout := (Midpoint * Scale - Offset) - (-Edge);
    Exit;
  end;
  Pos[0] := U * OptionS(P, 28) - PDouble(P)^;
  Pos[1] := V * OptionS(P, 32) - PDouble(P)^;
  Pos[2] := 0;
  Sample := Ext^.PMapFunc2(@Pos, OptionI(P, 12){$IFNDEF CPUI386}, Ext^.FormulaMaps{$ENDIF});
  D := H - (Channel(76) * Scale - Offset);
  if Edge >= D then D := Edge;
  It^.Rout := D;
  It^.Dfree1 := (Channel(80) + OptionS(P, 84)) * OptionS(P, 88);
end;
