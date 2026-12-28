procedure NativeMobiusTpx(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  X1, Y1, Z1, X2, Y2, Z2, R, R1, R2, F, Den: Double;

  // Triplex product of the original point and a coefficient, followed
  // by a translation. The stock polar-axis case has two nonzero lanes.
  procedure Affine(Offset: Integer; out A, B, C: Double);
  var
    U, V, W1, S, T: Double;
  begin
    U := OptionD(P, Offset);
    V := OptionD(P, Offset + 8);
    W1 := OptionD(P, Offset + 16);
    S := Sqrt(Sqr(U) + Sqr(V));
    T := R * S;
    if (T = 0) or IsNan(T) then
    begin
      A := -z * W1;
      B := z * W1;
    end
    else
    begin
      T := 1 - z * W1 / T;
      A := T * (x * U - y * V);
      B := T * (U * y + x * V);
    end;
    C := R * W1 + S * z;
    A := A + OptionD(P, Offset + 24);
    B := B + OptionD(P, Offset + 32);
    C := C + OptionD(P, Offset + 40);
  end;

begin
  P := It^.PVar;
  K := PDouble(P);
  R := Sqrt(Sqr(x) + Sqr(y));
  Affine(64, X2, Y2, Z2);
  Den := Sqr(X2) + Sqr(Y2) + Sqr(Z2);
  if IsNan(Den) or (Den <= K[0]) then
  begin
    x := K[1];
    y := K[1];
    z := K[1];
    Exit;
  end;
  Affine(16, X1, Y1, Z1);
  Den := 1 / Den;
  R1 := Sqrt(Sqr(X1) + Sqr(Y1));
  R2 := Sqrt(Sqr(X2) + Sqr(Y2));
  F := R1 * R2;
  if (F = 0) or IsNan(F) then
  begin
    x := Z1 * Z2;
    y := -Z1 * Z2;
  end
  else
  begin
    F := Z1 * Z2 / F + 1;
    x := (X1 * X2 + Y1 * Y2) * Den * F;
    y := (X2 * Y1 - X1 * Y2) * Den * F;
  end;
  z := (R2 * Z1 - R1 * Z2) * Den;
end;

procedure Nativee3Dtess(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  X0, Y0, Z0, Inner, Outer, Hi, Lo, Next, Width, Largest: Double;
  Level, Axis, Depth: Integer;

  procedure MapShell(var A, B, C: Double);
  begin
    A := (A - (Hi + Lo) * (Largest / A) * K[0]) * K[1] * Inner / Width;
    B := B / Width;
    C := C / Width;
    B := (K[0] - NearestIFS(B + K[0]) + B) * K[1] * Inner;
    C := (K[0] - NearestIFS(C + K[0]) + C) * K[1] * Inner;
  end;

begin
  P := It^.PVar;
  K := PDouble(P);
  Outer := OptionD(P, 40);
  Inner := OptionD(P, 48);
  X0 := OptionD(P, 16);
  Y0 := OptionD(P, 24);
  Z0 := OptionD(P, 32);
  x := x * OptionD(P, 56) + X0;
  y := y * OptionD(P, 56) + Y0;
  z := z * OptionD(P, 56) + Z0;
  case OptionI(P, 60) of
    1: Lo := K[0];
    2: Lo := K[2];
    3: Lo := K[3];
    else Lo := 1;
  end;
  Hi := (Lo + 1) * Lo;
  Depth := OptionI(P, 64);
  Level := 1;
  Largest := Abs(x);
  Axis := 0;
  if Abs(y) >= Largest then begin Axis := 1; Largest := Abs(y); end;
  if Abs(z) >= Largest then begin Axis := 2; Largest := Abs(z); end;
  repeat
    Width := Hi - Lo;
    if (Largest < Hi) and (Largest >= Lo) then
    begin
      case Axis of
        0: MapShell(x, y, z);
        1: MapShell(y, x, z);
        2: MapShell(z, y, x);
      end;
      Break;
    end;
    Next := (Hi - Lo) * K[0] + Hi;
    Lo := Hi;
    Hi := Next;
    Inc(Level);
  until (Level > Depth) or (Hi - Lo < K[4]);
  x := x * Outer - X0;
  y := y * Outer - Y0;
  z := z * Outer - Z0;
end;

procedure NativeIFStess(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  A, B, C, U, V, SN, CS, SignY, Atom, Dispersion, Scale: Double;
  Variation, Depth: Integer;
  I: Cardinal;
begin
  P := It^.PVar;
  K := PDouble(P);
  x := x + OptionD(P, 16);
  y := y + OptionD(P, 24);
  z := z + OptionD(P, 32);
  A := x;
  B := y;
  C := z;
  Scale := OptionD(P, 40);
  Dispersion := OptionD(P, 48);
  Atom := OptionD(P, 56);
  Variation := OptionI(P, 72);
  Depth := OptionI(P, 68);
  SinCosD(OptionD(P, 64) * K[2], SN, CS);
  if (Abs(A) < Atom) and ((Abs(B) >= Atom) or (Abs(C) >= Atom)) then
  begin
    I := 0;
    repeat
      if Variation >= 4 then
      begin
        SignY := Abs(B);
        if SignY <> 0 then SignY := SignY / B;
        U := B - SignY * Dispersion;
        V := C - Dispersion * K[0];
        if SignY < 0 then
        begin
          B := U * CS + V * SN;
          C := -U * SN + V * CS;
        end
        else
        begin
          B := U * CS - V * SN;
          C := U * SN + V * CS;
        end;
      end
      else
      begin
        SignY := 1;
        if C > B then
        begin
          C := C - Dispersion * K[1];
          SignY := -1;
        end
        else B := B - Dispersion * K[1];
        U := -B * SN - C * CS;
        V := B * CS - C * SN;
        B := U;
        C := V;
        if SignY < 0 then
        case Variation of
          1: begin B := -U; C := -V; end;
          2: begin B := V; C := U; end;
          3: begin B := -V; C := -U; end;
        end;
      end;
      B := B / K[1];
      C := C / K[1];
      if (Abs(B) < Atom) and (Abs(C) < Atom) then
      begin
        A := A / K[1];
        y := B;
        z := C;
        Break;
      end;
      // The formula reads the upper word of its 8-byte integer slot for
      // the depth limit, then the whole slot as a double on failure.
      if (I >= PCardinal(PByte(P) + 28)^) or (I >= Cardinal(Depth)) or
         (I >= 50) then
      begin
        x := K[3] * x;
        y := K[3] * y;
        z := K[3] * z;
        Exit;
      end;
      Inc(I);
      A := A / K[1];
    until False;
  end;
  x := A * Scale - OptionD(P, 16);
  y := y * Scale - OptionD(P, 24);
  z := z * Scale - OptionD(P, 32);
end;

procedure NativeTetraFoldingPow2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  M: array[0..8] of Double;
  I, First, Second: Integer;
  Edge, R, Factor, X1: Double;

  procedure FoldPass(Flip: Integer; Gain: Double);
  var
    A, B, C: Double;
    U: Integer;
  begin
    // Each pass reflects one axis of the previous rotation matrix.
    if Flip >= 0 then
      for U := 0 to 8 do
        if ((U div 3) = Flip) xor ((U mod 3) = Flip) then M[U] := -M[U];
    A := x * M[0] + y * M[1] + z * M[2];
    B := x * M[3] + y * M[4] + z * M[5];
    C := x * M[6] + y * M[7] + z * M[8];
    if OptionI(P, 100) = 1 then
      A := -(A - (Abs(A + Edge) - Abs(A - Edge)))
    else A := Edge - Abs(A - Edge);
    A := A * Gain;
    x := A * M[0] + B * M[3] + C * M[6];
    y := A * M[1] + B * M[4] + C * M[7];
    z := A * M[2] + B * M[5] + C * M[8];
  end;

begin
  P := It^.PVar;
  Edge := OptionD(P, 56);
  for I := 0 to 8 do M[I] := OptionS(P, 60 + I * 4);
  case OptionI(P, 96) of
    0: begin First := 2; Second := 1; end;
    1: begin First := 1; Second := 2; end;
    2: begin First := 0; Second := 1; end;
    else begin First := 1; Second := 0; end;
  end;
  FoldPass(-1, OptionD(P, 108));
  FoldPass(First, 1);
  FoldPass(Second, 1);
  FoldPass(First, 1);
  R := Sqr(x) + (Sqr(y) + OptionD(P, 40));
  if R < 0 then
  begin
    x := 0; y := 0; z := 0;
  end
  else if (R = 0) or IsNan(R) then
  begin
    x := It^.J1; y := It^.J2; z := It^.J3;
  end
  else
  begin
    Factor := OptionD(P, 48) - Sqr(z) / R;
    X1 := (Sqr(x) - Sqr(y)) * OptionD(P, 16) * Factor + It^.J1;
    y := x * y * OptionD(P, 24) * Factor + It^.J2;
    z := z * Sqrt(R) * OptionD(P, 32) + It^.J3;
    x := X1;
  end;
end;
