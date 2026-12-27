// Both VS callbacks retain the radius and multiplier in x87 registers
// through the orbit update. The lower branch uses the original box scale.
procedure FinishBoxVS(var x, y, z, w: Double; It: TPIteration3D;
  A, B, C, R: Extended); inline;
var
  M: Extended;
begin
  if not (R >= OptionD(It^.PVar, 32)) then M := OptionD(It^.PVar, 24)
  else if R <= 1 then M := It^.VaryScale / R
  else M := It^.VaryScale;
  w := w * M;
  z := C * M + It^.J3;
  y := B * M + It^.J2;
  x := A * M + It^.J1;
end;

function ABoxVSRadius(P: Pointer; Mode: Integer; X, Y, Z: Extended): Extended;
var
  M1, M2, XX, YY, ZZ, Axial, Radial, T: Extended;
  SavedX, SavedY, SavedZ, SavedSum: Double;
begin
  M1 := OptionD(P, 60);
  M2 := OptionD(P, 68);
  XX := Sqr(X);
  YY := Sqr(Y);
  ZZ := Sqr(Z);
  // The stock stack holds Z,Y,X. Most shapes have their axis along X.
  case Mode of
    1: Result := (Sqr(Sqrt(ZZ + YY) - M1) + XX) * M2;
    2, 3: begin
      if M1 >= Abs(X) then Axial := Sqr(M1 - Abs(X)) else Axial := 0;
      Radial := (ZZ + YY) * M2;
      if (Radial >= Axial) = (Mode = 2) then Result := Radial
      else Result := Axial;
    end;
    4..7: begin
      if Mode < 6 then
      begin
        Axial := Abs(X);
        Radial := ZZ + YY;
      end
      else
      begin
        Axial := XX;
        if YY >= ZZ then Radial := YY else Radial := ZZ;
      end;
      if M1 >= Axial then Axial := M1 - Axial else Axial := 1;
      Radial := Radial * M2;
      // Modes 4 and 6 divide on equality. Modes 5 and 7 take the other path.
      if (Axial >= Radial) <> Odd(Mode) then Result := Radial / Axial
      else Result := Radial;
    end;
    8: Result := (XX * (XX - M1) + (ZZ + YY)) * M2;
    9: begin
      SavedSum := Sqr(XX) + Sqr(YY) + Sqr(ZZ);
      Result := (XX + YY + ZZ) * M2 + SavedSum + M1;
    end;
    10: Result := (Sqr(XX) + Sqr(YY) + Sqr(ZZ)) * M2 - M1;
    11: begin
      // These squares are stored as Doubles before the polynomial uses them.
      SavedX := XX;
      SavedY := YY;
      SavedZ := ZZ;
      XX := SavedX;
      YY := SavedY;
      ZZ := SavedZ;
      T := X * Y * Z * PDouble(P)[0] + XX * YY * ZZ;
      T := T + (XX * YY + XX * ZZ + ZZ * YY) * M1;
      T := T + (XX + YY + ZZ) * M1 * M1;
      Result := (T + M2) * PDouble(P)[1];
    end;
    12: begin
      T := -X * M1 + Sqrt(ZZ + YY) * M2;
      if 0 >= T then T := 0;
      Result := Sqr(T);
    end;
    13: begin
      if 1 >= -X then T := -X else T := 1;
      Result := (T * M1 + (ZZ + YY)) * M2;
    end;
    14: begin
      Axial := XX * M1 + YY;
      Radial := XX * M1 + ZZ;
      if Radial >= Axial then Result := Radial * M2
      else Result := Axial * M2;
    end;
    15: begin
      if Abs(X) >= M1 then Axial := Sqr(Abs(X) - M1) else Axial := 0;
      Result := (ZZ + YY) * M2 + Axial;
    end;
    16: begin
      SavedX := ZZ + Sqr(Y - M1) + Sqr(X - M1);
      SavedY := Sqr(Z - M1) + YY + Sqr(X - M1);
      SavedZ := Sqr(Z - M1) + Sqr(Y - M1) + XX;
      SavedSum := Sqr(Z + M1) + Sqr(Y + M1) + Sqr(X + M1);
      T := SavedX;
      if SavedY >= T then T := SavedY;
      if SavedZ >= T then T := SavedZ;
      if SavedSum >= T then T := SavedSum;
      Result := T * M2;
    end;
    17: begin
      T := Abs(X);
      T := T + T;
      T := T + T;
      Result := Sqr((XX + XX + YY + ZZ) / T) * M2 + M1;
    end;
  else
    raise ERangeError.CreateFmt('Invalid ABoxVSShapes shape mode %d', [Mode]);
  end;
end;

procedure NativeABoxVSShapes(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Fold, R: Extended;

  function FoldAxis(V: Extended): Extended;
  begin
    if V >= Fold then Result := -V + (Fold + Fold)
    else if V >= -Fold then Result := V
    else Result := -V - (Fold + Fold);
  end;

begin
  P := It^.PVar;
  SurfVaryScale(It, 48);
  Fold := OptionD(P, 40);
  A := FoldAxis(x);
  B := FoldAxis(y);
  C := FoldAxis(z);
  R := ABoxVSRadius(P, OptionI(P, 52), A, B, C);
  FinishBoxVS(x, y, z, w, It, A, B, C, R);
end;

procedure NativeATetraVS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  M: array[0..2, 0..2] of Single;
  I, J, FirstAxis, SecondAxis: Integer;
  Tglad: Boolean;
  Fold, R: Extended;

  procedure RotateFold;
  var
    A, B, C, RX, RY, RZ: Extended;
  begin
    A := x;
    B := y;
    C := z;
    RX := A * M[0,0] + B * M[0,1] + C * M[0,2];
    RY := A * M[1,0] + B * M[1,1] + C * M[1,2];
    RZ := A * M[2,0] + B * M[2,1] + C * M[2,2];
    if Tglad then RX := -(RX - (Abs(RX + Fold) - Abs(RX - Fold)))
    else RX := -Abs(RX - Fold) + Fold;
    // The transposed rotation stores a Double point after each fold.
    x := RX * M[0,0] + RY * M[1,0] + RZ * M[2,0];
    y := RX * M[0,1] + RY * M[1,1] + RZ * M[2,1];
    z := RX * M[0,2] + RY * M[1,2] + RZ * M[2,2];
  end;

  procedure FlipAndFold(Axis: Integer);
  var
    K: Integer;
  begin
    // The sign changes accumulate in the local copy of the matrix.
    for K := 0 to 2 do
      if K <> Axis then
      begin
        M[Axis,K] := -M[Axis,K];
        M[K,Axis] := -M[K,Axis];
      end;
    RotateFold;
  end;

begin
  P := It^.PVar;
  Fold := OptionD(P, 40);
  Tglad := OptionI(P, 92) = 1;
  for I := 0 to 2 do
    for J := 0 to 2 do M[I,J] := OptionS(P, 52 + 12 * I + 4 * J);
  case OptionI(P, 88) of
    0: begin FirstAxis := 2; SecondAxis := 1; end;
    1: begin FirstAxis := 1; SecondAxis := 2; end;
    2: begin FirstAxis := 0; SecondAxis := 1; end;
  else
    FirstAxis := 1;
    SecondAxis := 0;
  end;
  RotateFold;
  FlipAndFold(FirstAxis);
  FlipAndFold(SecondAxis);
  FlipAndFold(FirstAxis);
  SurfVaryScale(It, 48);
  R := Sqr(Extended(x)) + (Sqr(Extended(y)) + Sqr(Extended(z)));
  FinishBoxVS(x, y, z, w, It, x, y, z, R);
end;
