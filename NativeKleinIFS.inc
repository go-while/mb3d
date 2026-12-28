// JosKn-KleinIFS and JosKn-ModIFS. Both use the Win32 worker's 53-bit
// significand, then round down from normalization through the final DE.
// Win64 Extended is Double, so keep the live coordinates in 80-bit slots.
// The explicit Double stores (including ModIFS X) are part of the formulas.
{$push}
{$asmmode intel}
type
  TKleinCoord = packed array[0..9] of Byte;
  TKleinOrbit = record
    X, Y, Z: TKleinCoord;
    Derivative, InvR2: Double;
  end;
  TKleinSample = record
    X, Y, Z: Double;
  end;

function KleinNormalizer(I, J, Epsilon: Double): Double;
var
  Value: Double;
begin
  asm
    fld I; fmul st(0),st(0); fld J; fmul st(0),st(0); faddp; fsqrt
    fcom Epsilon; fnstsw ax; test ah,$41; jnz @Keep
    fld1; fdivrp st(1),st(0)
  @Keep:
    fstp Value
  end ['rax'];
  Result := Value;
end;

procedure KleinStart(var O: TKleinOrbit; X, Y, Z, Radius: Double;
  P: Pointer; Invert, Modified: Boolean);
var
  CenterX, CenterY, CenterZ, StoredX: Double;
begin
  O.Derivative := 1;
  CenterX := OptionD(P, 76);
  CenterY := OptionD(P, 84);
  CenterZ := OptionD(P, 92);
  asm
    mov r10,O
    fld X; fld Y; fld Z
    cmp Invert,0; je @Store
    fsub CenterZ; fxch st(1); fsub CenterY; fxch st(2); fsub CenterX
    // X-CX, Z-CZ, Y-CY. Save r^2 for undoing the inversion on the DE.
    fld st(0); fmul st(0),st(0)
    fld st(3); fmul st(0),st(0); faddp
    fld st(2); fmul st(0),st(0); faddp
    fst qword ptr [r10+TKleinOrbit.InvR2]
    fld Radius; fmul st(0),st(0); fdivrp st(1),st(0)
    fmul st(1),st(0); fmul st(2),st(0); fmulp st(3),st(0)
    fadd CenterX; fxch st(2); fadd CenterY; fxch st(1); fadd CenterZ
  @Store:
    fstp tbyte ptr [r10+TKleinOrbit.Z]
    fstp tbyte ptr [r10+TKleinOrbit.Y]
    cmp Modified,0; je @KeepX
    fstp StoredX; fld StoredX
  @KeepX:
    fstp tbyte ptr [r10+TKleinOrbit.X]
  end ['r10'];
end;

// The quotient is stored as a Double before FISTP. Keep the two different
// subtraction orders since round-down breaks symmetry at a cell boundary.
function KleinCell(var A: TKleinCoord; Width, Period, Half: Double;
  Modified, Fold, Mirror, Stagger: Boolean): Integer;
var
  Quotient: Double;
  Cell: Integer;
begin
  asm
    mov r10,A
    fld tbyte ptr [r10]
    cmp Fold,0; je @Plain
    fld Width; fmul Half; faddp; fabs
    fld Width; fmul Half; faddp
    jmp @Index
  @Plain:
    fadd Width
    cmp Stagger,0; je @Index
    fsub Width
  @Index:
    fld st(0); fdiv Period; fstp Quotient
    fld Quotient; fistp Cell
    fild Cell; fmul Period
    cmp Modified,0; je @Klein
    fadd Width; fsubp
    cmp Mirror,0; je @Store
    test Cell,1; jz @Store
    fchs
    jmp @Store
  @Klein:
    fld Width; fchs; fsubrp st(1),st(0); faddp
  @Store:
    fstp tbyte ptr [r10]
  end ['r10'];
  Result := Cell;
end;

procedure KleinHexCorner(var O: TKleinOrbit; BoxX, BoxZ, Period, Slope: Double);
begin
  asm
    mov r10,O
    fld tbyte ptr [r10+TKleinOrbit.X]
    fld tbyte ptr [r10+TKleinOrbit.Z]
    fld st(1); fadd BoxX; fdiv BoxX
    fld st(1); fabs; fmul Slope; fdiv BoxZ; fsubp
    fldz; fcompp; fnstsw ax; test ah,$41; jnz @Store
    // Cross the sloping edge into the neighboring staggered cell.
    ftst; fnstsw ax; test ah,$01; jnz @Negative
    test ah,$40; jnz @Zero
    fld1; jmp @Shift
  @Negative:
    fld1; fchs; jmp @Shift
  @Zero:
    fldz
  @Shift:
    fmul BoxZ; fsubp; fxch st(1); fadd Period; fxch st(1)
  @Store:
    fstp tbyte ptr [r10+TKleinOrbit.Z]
    fstp tbyte ptr [r10+TKleinOrbit.X]
  end ['rax','r10'];
end;

procedure KleinFold(var O: TKleinOrbit; K: PDouble; R, Shear, BX, BZ,
  PeriodX, PeriodZ: Double; Flags: Integer; Modified: Boolean);
var
  Column, Row: Integer;
  Hex, Mirror: Boolean;
  Quotient: Double;
begin
  Hex := not Modified and ((Flags and 8) <> 0);
  Mirror := Modified and ((Flags and 8) <> 0);
  if not Modified then
    asm
      mov r10,O
      fld tbyte ptr [r10+TKleinOrbit.Y]; fmul Shear
      fld tbyte ptr [r10+TKleinOrbit.X]; faddp
      fstp tbyte ptr [r10+TKleinOrbit.X]
    end ['r10'];
  Column := KleinCell(O.X, BX, PeriodX, K[2], Modified,
    Modified and ((Flags and 32) <> 0), Mirror, False);
  KleinCell(O.Z, BZ, PeriodZ, K[2], Modified,
    Modified and ((Flags and 64) <> 0), Mirror, Hex and Odd(Column));
  if Hex then KleinHexCorner(O, BX, BZ, PeriodX, K[8]);
  if Odd(Flags) then
    asm
      mov r10,O
      fld tbyte ptr [r10+TKleinOrbit.Y]
      fld st(0); fdiv R; fstp Quotient
      fld Quotient; fistp Row
      fild Row; fld R; fchs; fmulp; faddp
      fstp tbyte ptr [r10+TKleinOrbit.Y]
    end ['r10'];
  if not Modified then
    asm
      mov r10,O
      fld tbyte ptr [r10+TKleinOrbit.X]
      fld tbyte ptr [r10+TKleinOrbit.Y]; fmul Shear; fsubp
      fstp tbyte ptr [r10+TKleinOrbit.X]
    end ['r10'];
end;

// The separator is R * (1/2 + sign(d) * (1-exp(-3.2*abs(d))) / 4).
// ModIFS bit 4 stops at the shifted separator instead of reflecting.
function KleinSeparate(var O: TKleinOrbit; R, I, J, Normalizer: Double;
  K: PDouble; Flags: Integer): Boolean;
var
  Half, Quarter, Decay, Shift, StoredX: Double;
  Stop: Boolean;
begin
  Half := K[2];
  Quarter := K[3];
  Decay := K[4];
  Shift := K[1];
  Stop := False;
  asm
    mov r10,O
    fld tbyte ptr [r10+TKleinOrbit.X]; fld I; fmul Half; faddp; fmul I
    fld tbyte ptr [r10+TKleinOrbit.Z]; fld J; fmul Half; faddp; fmul J
    fsubp; fmul Normalizer
    ftst; fnstsw ax; test ah,$01; jnz @Negative
    test ah,$40; jnz @Zero
    fld1; jmp @Curve
  @Negative:
    fld1; fchs; jmp @Curve
  @Zero:
    fldz
  @Curve:
    fxch st(1); fabs; fmul Decay; fldl2e; fmulp
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fstp st(1)
    fld1; fsubrp st(1),st(0); fmulp; fmul Quarter; fadd Half; fmul R
    fld tbyte ptr [r10+TKleinOrbit.Y]
    test Flags,16; jz @Reflect
    fsubp; fld Shift; fmul R; fsubp
    fldz; fcompp; fnstsw ax; test ah,$41; jnz @Finish
    fld tbyte ptr [r10+TKleinOrbit.X]; fstp StoredX
    fld StoredX; fstp tbyte ptr [r10+TKleinOrbit.X]
    mov Stop,1
    jmp @Finish
  @Reflect:
    fcompp; fnstsw ax; test ah,$41; jnz @Finish
    fld I; fchs; fld tbyte ptr [r10+TKleinOrbit.X]; fsubp
    fstp tbyte ptr [r10+TKleinOrbit.X]
    fld tbyte ptr [r10+TKleinOrbit.Y]; fsubr R
    fstp tbyte ptr [r10+TKleinOrbit.Y]
    fld tbyte ptr [r10+TKleinOrbit.Z]; fsubr J
    fstp tbyte ptr [r10+TKleinOrbit.Z]
  @Finish:
  end ['rax','r10'];
  Result := Stop;
end;

// Invert the folded point, translate it, and accumulate the derivative.
// Only ModIFS adds a Julia term, using the point before this inversion.
procedure KleinStep(var O: TKleinOrbit; R, I, J, JM, JuliaX, JuliaY: Double;
  Flags: Integer; Modified, AddJulia: Boolean);
var
  StoredX, YY: Double;
begin
  asm
    mov r10,O
    fld tbyte ptr [r10+TKleinOrbit.Z]
    test Flags,256; jz @KeepZ
    fabs
  @KeepZ:
    fld tbyte ptr [r10+TKleinOrbit.Y]
    fld tbyte ptr [r10+TKleinOrbit.X]
    test Flags,128; jz @KeepX
    fabs
  @KeepX:
    fld st(0); fmul st(0),st(0)
    fld st(2); fmul st(0),st(0); fst YY
    fadd st(0),st(1); fld st(4); fmul st(0),st(0); faddp
    fld1; fdivrp st(1),st(0)
    fld st(0); fmul qword ptr [r10+TKleinOrbit.Derivative]
    fstp qword ptr [r10+TKleinOrbit.Derivative]
    // -1/r^2, X^2, X, Y, Z
    fchs; fmul st(4),st(0)
    fld st(2); fmul st(0),st(1); fld I; fchs; fsubrp st(1),st(0)
    cmp Modified,0; je @SaveX
    fstp StoredX; fld StoredX
  @SaveX:
    fstp tbyte ptr [r10+TKleinOrbit.X]
    fmul st(0),st(3); fadd R
    // New Y, X^2, X, Y, -Z/r^2
    cmp AddJulia,0; je @NoJulia
    fxch st(1); fsub YY; fadd JuliaX; fmul JM; fadd StoredX
    fstp StoredX; fld StoredX; fstp tbyte ptr [r10+TKleinOrbit.X]
    fxch st(2); fmulp; fld st(0); fadd JuliaY; faddp; fmul JM; faddp
    jmp @Store
  @NoJulia:
    fstp st(3); fstp st(0); fstp st(0)
  @Store:
    fstp tbyte ptr [r10+TKleinOrbit.Y]
    fsubr J; fstp tbyte ptr [r10+TKleinOrbit.Z]
  end ['r10'];
end;

// Compare the live point to the Double sample two iterations back. An
// early exit leaves the preceding sample in place for the orbit color.
function KleinCycle(var O: TKleinOrbit; const TwoBack: TKleinSample;
  Epsilon: Double; var Current: TKleinSample): Boolean;
var
  AX0, AY0, AZ0, PX, PY, PZ: Double;
  Stop: Boolean;
begin
  AX0 := TwoBack.X;
  AY0 := TwoBack.Y;
  AZ0 := TwoBack.Z;
  asm
    mov r10,O
    fld tbyte ptr [r10+TKleinOrbit.X]; fst PX; fsub AX0; fmul st(0),st(0)
    fld tbyte ptr [r10+TKleinOrbit.Y]; fst PY; fsub AY0; fmul st(0),st(0); faddp
    fld tbyte ptr [r10+TKleinOrbit.Z]; fst PZ; fsub AZ0; fmul st(0),st(0); faddp
    fld Epsilon; fcompp; fnstsw ax; test ah,$41; setz Stop
  end ['rax','r10'];
  Result := Stop;
  if not Stop then
  begin
    Current.X := PX;
    Current.Y := PY;
    Current.Z := PZ;
  end;
end;

function KleinTrap(Count: Integer; Y, Weight, Base: Double): Double;
var
  Value: Double;
begin
  asm
    fld Base; fsub Weight; fmul Y
    fild Count; fsqrt; fmul Weight; fadd Base
    fdivp; fstp Value
  end;
  Result := Value;
end;

// Evaluate once even for zero final iterations, then after each inverse
// action. KleinIFS folds Y in place. ModIFS folds only the distance sample.
// Keep the derivative and best estimate live through the last inversion.
function KleinDistance(var O: TKleinOrbit; R, I, J, ClampY, ClampDF,
  Limit, Radius: Double; Flags, Count: Integer; Modified: Boolean): Double;
var
  Value: Double;
begin
  asm
    mov r10,O
    fld tbyte ptr [r10+TKleinOrbit.Z]
    fld tbyte ptr [r10+TKleinOrbit.Y]
    fld tbyte ptr [r10+TKleinOrbit.X]
    fld Limit; fld qword ptr [r10+TKleinOrbit.Derivative]
  @Sample:
    // Derivative, best, X, Y, Z
    fld st(3); test Flags,2; jnz @Clamp
    fsubr R; fcom st(4); fnstsw ax; test ah,$41; jnz @Fold
    fstp st(0); fld st(3)
  @Fold:
    cmp Modified,0; jne @Clamp
    fst st(4)
  @Clamp:
    fld ClampY; fcom st(1); fnstsw ax; test ah,$41; jnz @UseClamp
    fstp st(0); jmp @Derivative
  @UseClamp:
    fstp st(1)
  @Derivative:
    fld st(1); fcom ClampDF; fnstsw ax; test ah,$41; jz @Divide
    fstp st(0); fld ClampDF
  @Divide:
    fdivp; fcom st(2); fnstsw ax; test ah,$41; jnz @Replace
    fstp st(0); jmp @Next
  @Replace:
    fstp st(2)
  @Next:
    cmp Count,0; jle @Finish
    dec Count
    fxch st(2); fadd I
    fxch st(3); fsubr R
    fxch st(4); fsub J
    // Z-J, best, derivative, X+I, R-Y
    fld st(3); fmul st(0),st(0)
    fld st(5); fmul st(0),st(0); faddp
    fld st(1); fmul st(0),st(0); faddp
    fld1; fdivrp st(1),st(0)
    fmul st(4),st(0); fmul st(5),st(0); fmul st(1),st(0); fmulp st(3),st(0)
    fxch st(4); fxch st(3); fxch st(2)
    jmp @Sample
  @Finish:
    fstp st(0); fstp st(3); fstp st(0); fstp st(0)
    test Flags,4; jz @Store
    fld qword ptr [r10+TKleinOrbit.InvR2]
    fld st(0); fmul st(0),st(2)
    fxch st(1); fsqrt; fmulp st(2),st(0)
    fxch st(1); fadd Radius; fdivp
  @Store:
    fstp Value
  end ['rax','r10'];
  Result := Value;
end;
{$pop}

procedure MeasureJosKn(X, Y, Z: Double; It: TPIteration3D; Modified: Boolean);
var
  P: Pointer;
  K: PDouble;
  O: TKleinOrbit;
  TwoBack, Previous, Current: TKleinSample;
  R, I, J, BX, BZ, Shear, Normalizer, PeriodX, PeriodZ, Epsilon: Double;
  JM, Radius, ParamX, ParamY, ClampY, ClampDF: Double;
  Flags, Iterations, FinalIterations, N: Integer;
  AddJulia: Boolean;
  SavedCW, TargetCW: Word;
begin
  P := It^.PVar;
  K := PDouble(P);
  R := OptionD(P, 16);
  I := OptionD(P, 24);
  BX := OptionD(P, 32);
  BZ := OptionD(P, 40);
  ParamX := OptionD(P, 48);
  ParamY := OptionD(P, 56);
  Iterations := Min(100, OptionI(P, 60));
  FinalIterations := Min(20, OptionI(P, 64));
  Flags := OptionI(P, 68);
  JM := OptionD(P, 100);
  J := OptionD(P, 108);
  Epsilon := K[9];
  Radius := JM;
  AddJulia := Modified and (Abs(JM) < K[3]);
  if AddJulia then Radius := 1;
  if Modified then
  begin
    ClampY := 1;
    ClampDF := 1;
    Shear := 0;
  end
  else
  begin
    Flags := Flags and 15;
    ClampY := ParamX;
    ClampDF := ParamY;
    Shear := I / R;
    if (Flags and 8) <> 0 then
    begin
      BZ := BZ * K[7];
      Epsilon := K[1];
    end;
  end;
  PeriodX := BX * K[5];
  PeriodZ := BZ * K[5];
  TwoBack.X := X - 1;
  TwoBack.Y := Y - 1;
  TwoBack.Z := Z - 1;
  Previous.X := X + 1;
  Previous.Y := Y + 1;
  Previous.Z := Z + 1;
  {$push}
  {$asmmode intel}
  asm
    mov TargetCW,$067F; fnstcw SavedCW; fldcw TargetCW
  end;
  try
    Normalizer := KleinNormalizer(I, J, K[9]);
    KleinStart(O, X, Y, Z, Radius, P, (Flags and 4) <> 0, Modified);
    N := 0;
    while N < Iterations do
    begin
      KleinFold(O, K, R, Shear, BX, BZ, PeriodX, PeriodZ, Flags, Modified);
      if KleinSeparate(O, R, I, J, Normalizer, K, Flags) then Break;
      KleinStep(O, R, I, J, JM, ParamX, ParamY, Flags, Modified, AddJulia);
      if KleinCycle(O, TwoBack, Epsilon, Current) then Break;
      Inc(N);
      TwoBack := Previous;
      Previous := Current;
    end;
    It^.Dfree1 := KleinTrap(N, Previous.Y, OptionD(P, 116), K[6]);
    It^.Rout := KleinDistance(O, R, I, J, ClampY, ClampDF, K[0], Radius,
      Flags, FinalIterations, Modified);
  finally
    asm
      fnclex; fldcw SavedCW
    end;
  end;
  {$pop}
end;

procedure NativeJosKnKleinIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureJosKn(x, y, z, It, False);
end;

procedure NativeJosKnModIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureJosKn(x, y, z, It, True);
end;
