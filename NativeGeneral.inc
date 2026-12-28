{$push}
{$asmmode intel}
// Preserve the unrounded FPATAN through both folded differences, using
// the supplied decimal half-pi constant and the worker precision.
function FoldedGeneralAngle(Y, X, Power, HalfPi: Double): Double;
var
  Value: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld Y; fld X; fpatan
    fld HalfPi; fadd st(0),st(1); fabs
    fld HalfPi; fsub st(0),st(2); fabs
    fsubp; fsubp; fmul Power; fstp Value
    fnclex; fldcw SavedCW
  end;
  Result := Value;
end;
{$pop}

// The same two argument selectors drive both the general bulb and the
// constant warp. Modes 9..11, 15..17 and 21..23 reverse the FPATAN pair.
function GeneralAngle(X, Y, Z, Power, HalfPi: Double; Mode, Tweak: Integer;
  Warp: Boolean): Double;
var
  A, B, C: Double;
begin
  case Mode of
    0: begin A := X; B := Y; end;
    1: begin A := X; B := Z; end;
    2: begin A := Y; B := X; end;
    3: begin A := Y; B := Z; end;
    4: begin A := Z; B := X; end;
    5: begin A := Z; B := Y; end;
    6..23:
      begin
        case Mode mod 3 of
          0: begin A := X; B := Z; C := Y; end;
          1: begin A := Y; B := Z; C := X; end;
          else begin A := Z; B := X; C := Y; end;
        end;
        if Mode < 12 then B := StockRadius(B, C, 0)
        else
        begin
          if Warp and (Mode in [17, 23]) then ExchangeStockAxes(B, C);
          B := Abs(B);
          C := Abs(C);
          // JA after AND AH,$41 selects the maximum. In modes 18..23
          // JC is never taken because AND also clears the carry flag.
          if (Mode >= 18) or (C > B) then B := C;
        end;
        if Mode mod 6 >= 3 then ExchangeStockAxes(A, B);
      end;
    else Exit(NaN);
  end;
  if Tweak in [1, 3] then
  begin
    // The test before FCHS also uses JC immediately after AND.
    B := Abs(B);
    Power := -Power;
  end;
  if Tweak in [2, 3] then
    Result := FoldedGeneralAngle(A, B, Power, HalfPi)
  else Result := ScaledStockAngle(A, B, Power);
end;

procedure GeneralPoint(var X, Y, Z: Double; Radius, ZScale, Theta, Phi: Double;
  Recipe: Integer);
var
  ST, CT, SP, CP: Double;
begin
  SinCosD(Theta, ST, CT);
  SinCosD(Phi, SP, CP);
  case Recipe of
    0:
      begin
        X := CT * CP * Radius;
        Y := ST * CP * Radius;
        Z := ZScale * SP * Radius;
      end;
    1:
      begin
        X := CT * SP * Radius;
        Y := ST * SP * Radius;
        Z := ZScale * CP * Radius;
      end;
    else
      begin
        X := CT * CP * Radius;
        Y := ST * Radius;
        Z := ZScale * CT * SP * Radius;
      end;
  end;
end;

procedure NativeGeneral(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C: Integer;
  Theta, Phi, Radius, Power: Double;
begin
  P := It^.PVar;
  A := OptionI(P, 52);
  B := OptionI(P, 56);
  C := OptionI(P, 60);
  if A <> 0 then x := Abs(x);
  if B <> 0 then y := Abs(y);
  if C <> 0 then z := Abs(z);
  Power := OptionD(P, 16);
  Theta := GeneralAngle(x, y, z, Power, PDouble(P)^, OptionI(P, 36), OptionI(P, 40), False);
  Phi := GeneralAngle(x, y, z, OptionD(P, 24), PDouble(P)^, OptionI(P, 44), OptionI(P, 48), False);
  Radius := StockRadiusPower(x, y, z, Power);
  GeneralPoint(x, y, z, Radius, OptionD(P, 32), Theta, Phi, OptionI(P, 64));
  if A = -1 then x := x + Abs(It^.J1) else x := x + It^.J1;
  if B = -1 then y := y + Abs(It^.J2) else y := y + It^.J2;
  if C = -1 then z := z + Abs(It^.J3) else z := z + It^.J3;
end;

procedure NativeGenCWarp(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  X1, Y1, Z1, Theta, Phi, Radius, F: Double;
begin
  P := It^.PVar;
  X1 := It^.J1;
  Y1 := It^.J2;
  Z1 := It^.J3;
  RotateStock(X1, Y1, Z1, P, 12);
  Theta := GeneralAngle(X1, Y1, Z1, OptionD(P, 52), 0, OptionI(P, 64), 0, True);
  Phi := GeneralAngle(X1, Y1, Z1, OptionD(P, 60), 0, OptionI(P, 68), 0, True);
  Radius := StockRadius(X1, Y1, Z1);
  GeneralPoint(X1, Y1, Z1, Radius, 1, Theta, Phi, OptionI(P, 72));
  F := OptionD(P, 80);
  X1 := It^.J1 * (1 - F) + X1 * F;
  Y1 := It^.J2 * (1 - F) + Y1 * F;
  Z1 := It^.J3 * (1 - F) + Z1 * F;
  F := OptionD(P, 88);
  It^.J1 := x * F + X1 * (1 - F);
  It^.J2 := y * F + Y1 * (1 - F);
  It^.J3 := z * F + Z1 * (1 - F);
end;

{$push}
{$asmmode intel}
// The conical and cylindrical selectors divide before the original
// radius leaves the x87 stack. In particular 0 / a tiny positive square
// is still zero, so it must select the inside of the transition.
function PartlyJuliaRadius(X, Y, Z: Double; P: Pointer): Double;
var
  Value: Double;
  TargetCW, SavedCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r10,P
    mov ecx,[r10-88]
    cmp ecx,-2; je @CheckZ
    cmp ecx,-4; jne @Shape
  @CheckZ:
    fld Z; fsub qword ptr [r10-32]; fldz; fcompp
    fnstsw ax; test ah,$41; jnz @Shape
    fld1; jmp @Store
  @Shape:
    fld X; fsub qword ptr [r10-16]
    fld Y; fsub qword ptr [r10-24]
    cmp ecx,1; je @Box
    cmp ecx,4; je @Box
    cmp ecx,-4; je @Box
    fmul st(0),st(0); fxch st(1); fmul st(0),st(0); fxch st(1)
    cmp ecx,3; je @Cylinder
    cmp ecx,-2; je @Cone
    cmp ecx,2; je @ConeSquared
    fld Z; fsub qword ptr [r10-32]; fmul st(0),st(0)
    faddp; faddp; fsqrt; jmp @Divide
  @Cylinder:
    faddp; fsqrt; jmp @Divide
  @Cone:
    faddp; fsqrt; fld Z; fsub qword ptr [r10-32]; fdivp; jmp @Divide
  @ConeSquared:
    faddp; fld Z; fsub qword ptr [r10-32]; fmul st(0),st(0)
    fdivp; fsqrt; jmp @Divide
  @Box:
    fabs; fxch st(1); fabs; fxch st(1)
    cmp ecx,1; jne @MaxXY
    fld Z; fsub qword ptr [r10-32]; fabs
    fcom st(1); fnstsw ax; test ah,$41; jnz @UseY
    fstp st(1); jmp @MaxXY
  @UseY:
    fstp st(0)
  @MaxXY:
    fcom st(1); fnstsw ax; test ah,$41; jnz @UseX
    fstp st(1); jmp @MaxDone
  @UseX:
    fstp st(0)
  @MaxDone:
    cmp ecx,1; je @Divide
    fld Z; fsub qword ptr [r10-32]; fabs; fdivp
  @Divide:
    fdiv qword ptr [r10-40]
  @Store:
    fstp Value
    fnclex; fldcw SavedCW
  end ['rax','rcx','r10'];
  Result := Value;
end;
{$pop}

procedure NativePartlyJuliaR(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, R, F, Center: Double;
  Inside: Boolean;
begin
  P := It^.PVar;
  R := PartlyJuliaRadius(x, y, z, P);
  Inside := OptionI(P, 76) = 1;
  A := OptionD(P, 56);
  B := OptionD(P, 64);
  C := OptionD(P, 72);
  if IsNan(R) or (R >= 1) then
  begin
    if not Inside then
    begin
      It^.J1 := A;
      It^.J2 := B;
      It^.J3 := C;
    end;
    Exit;
  end;

  Center := OptionD(P, 84);
  R := R - OptionD(P, 48);
  if R < 0 then
  begin
    if Inside then
    begin
      It^.J1 := A;
      It^.J2 := B;
      It^.J3 := C;
    end
    else
    begin
      It^.J1 := It^.J1 - Center * OptionD(P, 16);
      It^.J2 := It^.J2 - Center * OptionD(P, 24);
      It^.J3 := It^.J3 - Center * OptionD(P, 32);
    end;
    F := Center;
  end
  else
  begin
    R := R / (1 - OptionD(P, 48));
    if Inside then
    begin
      It^.J1 := R * It^.J1 + (1 - R) * A;
      It^.J2 := R * It^.J2 + (1 - R) * B;
      It^.J3 := R * It^.J3 + (1 - R) * C;
    end
    else
    begin
      It^.J1 := R * A + (1 - R) * (It^.J1 - Center * OptionD(P, 16));
      It^.J2 := R * B + (1 - R) * (It^.J2 - Center * OptionD(P, 24));
      It^.J3 := R * C + (1 - R) * (It^.J3 - Center * OptionD(P, 32));
    end;
    F := (1 - R) * Center;
  end;
  x := x - OptionD(P, 16) * F;
  y := y - OptionD(P, 24) * F;
  z := z - OptionD(P, 32) * F;
end;
