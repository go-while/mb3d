// The pseudo-random transforms use the low 14 bits of each seeded
// product. Compute those bits directly without overflowing an Integer.
function PhaseSeed(It: TPIteration3D): Integer; inline;
begin
  Inc(It^.bFirstIt);
  Result := ((It^.bFirstIt and $3FFF) - $3D07) and $3FFF;
  Result := (Result * Result) and $3FFF;
end;

function PhaseValue(P: Pointer; Seed, Offset: Integer): Integer; inline;
begin
  Result := (Seed * (OptionI(P, Offset) and $3FFF)) and $3FFF;
end;

procedure NativeTranslateRnd(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Seed: Integer;
  K: PDouble;
begin
  P := It^.PVar;
  K := PDouble(P);
  Seed := PhaseSeed(It);
  x := x + (PhaseValue(P, Seed, 36) * K[1] - K[0]) * OptionD(P, 16);
  y := y + (PhaseValue(P, Seed, 40) * K[1] - K[0]) * OptionD(P, 24);
  z := z + (PhaseValue(P, Seed, 44) * K[1] - K[0]) * OptionD(P, 32);
end;

procedure PhaseTurn(var A, B: Double; S, C: Double); inline;
var U: Double;
begin
  U := A * C + B * S;
  B := B * C - A * S;
  A := U;
end;

procedure NativeRotateRnd(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Seed: Integer;
  K: PDouble;

  procedure Turn(var A, B: Double; Amplitude: Double; Offset: Integer);
  var
    S, C: Double;
    Reverse: Boolean;
  begin
    if not (Abs(Amplitude) <= 2) then Exit;
    S := (PhaseValue(P, Seed, Offset) * K[1] - 1) * Amplitude;
    Reverse := (S > 1) or (S <= -1);
    if S > 1 then S := 2 - S
    else if S <= -1 then S := -(S + 2);
    C := Sqrt(1 - Sqr(S));
    if Reverse then C := -C;
    PhaseTurn(A, B, S, C);
  end;

begin
  P := It^.PVar;
  K := PDouble(P);
  Seed := PhaseSeed(It);
  Turn(x, y, OptionD(P, 16), 36);
  Turn(x, z, OptionD(P, 24), 40);
  Turn(y, z, OptionD(P, 32), 44);
end;

{$push}
{$asmmode intel}
procedure TurnOnVisit(var X, Y, Z: Double; It: TPIteration3D; UsePower: Boolean);
var
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,X; mov rdx,Y; mov r8,Z
    mov r9,It
    mov r10,[r9+TIteration3D.PVar]

    // Reference frame. The matrix is Single, each completed axis is Double.
    fld qword ptr [r8]; fld qword ptr [rdx]; fld qword ptr [rcx]
    fld st(0); fmul dword ptr [r10-36]
    fld st(2); fmul dword ptr [r10-40]; faddp st(1),st(0)
    fld st(3); fmul dword ptr [r10-44]; faddp st(1),st(0)
    fld st(1); fmul dword ptr [r10-12]
    fld st(3); fmul dword ptr [r10-16]; faddp st(1),st(0)
    fld st(4); fmul dword ptr [r10-20]; faddp st(1),st(0)
    fxch st(2); fmul dword ptr [r10-24]
    fxch st(3); fmul dword ptr [r10-28]; faddp st(3),st(0)
    fxch st(3); fmul dword ptr [r10-32]; faddp st(2),st(0)
    fstp qword ptr [rcx]; fstp qword ptr [rdx]; fstp qword ptr [r8]

    fld qword ptr [rdx]; fld qword ptr [rcx]
    inc dword ptr [r9+TIteration3D.bFirstIt]
    fild dword ptr [r9+TIteration3D.bFirstIt]
    cmp UsePower,0
    je @Degrees
    // Keep both constant loads and the stock natural-log conversion.
    fsub qword ptr [r10-60]; fld qword ptr [r10-68]
    fxch st(1); fabs; fldln2; fxch st(1); fyl2x
    fxch st(1); fmulp st(1),st(0); fldl2e; fmulp st(1),st(0)
    fld st(0); frndint; fsub st(1),st(0); fxch st(1)
    f2xm1; fld1; faddp st(1),st(0); fscale; fstp st(1)
  @Degrees:
    fmul qword ptr [r10-52]; fmul qword ptr [r10]
    fsincos
    fnstsw ax; test ah,$04; jz @Turn
    // C2 set: only the argument remains above X,Y. Supply two indefinite
    // results explicitly instead of reading an empty x87 stack slot.
    fstp st(0); fldz; fdiv st(0),st(0); fld st(0)
  @Turn:
    // ST = cos, sin, X, Y. Neither trigonometric result spills to Double.
    fld st(0); fmul st(0),st(3)
    fld st(2); fmul st(0),st(5); faddp st(1),st(0)
    fstp qword ptr [rcx]
    fmulp st(3),st(0); fmulp st(1),st(0); fsubp st(1),st(0)
    fstp qword ptr [rdx]

    // Transpose, reloading the rounded planar coordinates.
    fld qword ptr [r8]; fld qword ptr [rdx]; fld qword ptr [rcx]
    fld st(0); fmul dword ptr [r10-20]
    fld st(2); fmul dword ptr [r10-32]; faddp st(1),st(0)
    fld st(3); fmul dword ptr [r10-44]; faddp st(1),st(0)
    fld st(1); fmul dword ptr [r10-12]
    fld st(3); fmul dword ptr [r10-24]; faddp st(1),st(0)
    fld st(4); fmul dword ptr [r10-36]; faddp st(1),st(0)
    fxch st(2); fmul dword ptr [r10-16]
    fxch st(3); fmul dword ptr [r10-28]; faddp st(3),st(0)
    fxch st(3); fmul dword ptr [r10-40]; faddp st(2),st(0)
    fstp qword ptr [rcx]; fstp qword ptr [rdx]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;
{$pop}

// The two plain variants contain identical instructions.
procedure NativeRotatePlaneOnIts(var x, y, z, w: Double; It: TPIteration3D);
begin
  TurnOnVisit(x, y, z, It, False);
end;

procedure NativeRotateXYonIts(var x, y, z, w: Double; It: TPIteration3D);
begin
  TurnOnVisit(x, y, z, It, False);
end;

procedure NativeRotateXYonItsP(var x, y, z, w: Double; It: TPIteration3D);
begin
  TurnOnVisit(x, y, z, It, True);
end;

// These formulas use a small polynomial after range reduction, not FSIN.
// An out-of-range FIST leaves the signed integer indefinite value.
function GnarlSine(V: Double; K: PDouble): Double;
var
  HalfTurns: Integer;
  R2: Double;
begin
  V := V * K[0];
  if (V >= -2147483648.5) and (V < 2147483647.5) then HalfTurns := Round(V)
  else HalfTurns := Low(Integer);
  V := V - HalfTurns;
  R2 := Sqr(V);
  Result := (((K[4] * R2 + K[3]) * R2 + K[2]) * R2 + K[1]) * V;
  if Odd(HalfTurns) then Result := -Result;
end;

function GnarlPhase(V, A, B: Double; K: PDouble): Double; inline;
begin
  Result := GnarlSine(V + GnarlSine(A * (V + GnarlSine(B * V, K)), K), K);
end;

procedure Nativegnarl2Dfast(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, M, U: Double;
begin
  P := It^.PVar;
  M := OptionD(P, 16); A := OptionD(P, 40); B := OptionD(P, 48);
  U := (x - GnarlPhase(y,A,B,P) * OptionD(P, 24)) * M;
  y := (y - GnarlPhase(x,A,B,P) * OptionD(P, 32)) * M;
  x := U;
end;

procedure Nativegnarl3Dfast(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, M, U, V: Double;
begin
  P := It^.PVar;
  M := OptionD(P, 16); A := OptionD(P, 48); B := OptionD(P, 56);
  U := (x - GnarlPhase(z,A,B,P) * OptionD(P, 24)) * M;
  V := (y - GnarlPhase(x,A,B,P) * OptionD(P, 32)) * M;
  z := (z - GnarlPhase(y,A,B,P) * OptionD(P, 40)) * M;
  x := U; y := V;
end;

procedure Nativegnarl2D2fast(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  A, B, G, M, Step, U, V: Double;
begin
  K := PDouble(It^.PVar);
  M := OptionD(K, 16); Step := OptionD(K, 24);
  A := OptionD(K, 40); B := OptionD(K, 48); G := OptionD(K, 56);
  U := A * GnarlSine(x + GnarlSine(x+K[5], K)*B, K);
  V := GnarlSine((y + GnarlSine(y+K[5], K)*B)*A, K);
  // Both outputs use the X step and the final stores cross the axes.
  U := (GnarlSine((y+x)*G - U, K) * Step + y) * M;
  y := (GnarlSine(V + (x-y)*G, K) * Step + x) * M;
  x := U;
end;

procedure Nativedynamicfast(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  A, B, G, D, M, U, V: Double;

  function Update(Coord, Next, Last: Double): Double; inline;
  begin
    Result := (Coord - (GnarlSine(Next*G + K[5], K) * A +
              GnarlSine(Last*D, K) * B)) * M;
  end;

begin
  K := PDouble(It^.PVar);
  M := OptionD(K, 16); A := OptionD(K, 24); B := OptionD(K, 32);
  G := OptionD(K, 40); D := OptionD(K, 48);
  U := Update(x, y, z);
  V := Update(y, z, x);
  z := Update(z, x, y);
  x := U; y := V;
end;

// The two integer-power formulas use the same planar powers. The
// order of squares and multiplies matches the original paired lanes.
procedure ComplexTurn(var A, B: Double; Power: Integer; Flip: Boolean);
var
  X, Y, XX, YY: Double;

  procedure Multiply(C, D: Double); inline;
  var U: Double;
  begin
    U := A*C - B*D;
    B := B*C + A*D;
    A := U;
  end;

begin
  if Flip then ExchangeStockAxes(A, B);
  X := A; Y := B;
  Multiply(A, B);
  if Power >= 4 then
  begin
    XX := A; YY := B;
    Multiply(A, B);
    if Power >= 8 then Multiply(A, B);
    if (Power >= 10) or (Power in [6,7]) then Multiply(XX, YY);
  end;
  if (Power > 2) and Odd(Power) then Multiply(X, Y);
  if Flip then ExchangeStockAxes(A, B);
end;

function RotateIntegerPower(var X, Y, Z: Double; Power, Axis: Integer;
  RotateC: Boolean): Double;
var Flip: Boolean;

  procedure Pair(var A, B: Double);
  var Radius, Scale: Double;
  begin
    Radius := Sqrt(Sqr(A) + Sqr(B));
    Scale := 1 / Radius;
    A := A * Scale;
    B := B * Scale;
    ComplexTurn(A, B, Power, Flip);
    A := A * Radius;
    B := B * Radius;
  end;

  procedure Around(var A, B, C: Double);
  var Radius, Rotated: Double;
  begin
    Radius := Sqrt(Sqr(A) + Sqr(B));
    Rotated := Radius;
    ComplexTurn(Rotated, C, Power, Flip);
    Rotated := Rotated / Radius;
    A := A * Rotated;
    B := B * Rotated;
  end;

begin
  Flip := Axis >= 6;
  if Flip then Dec(Axis, 6);
  // SUB 1 followed by JNS wraps for Low(Integer). The two original
  // routines split the cases in a different order for this one selector.
  if Axis = Low(Integer) then
    if RotateC then Axis := 5 else Axis := 2;
  // Return the high lane of XMM1 after the final shuffle. The scalar
  // multiply of Z which follows in Win32 leaves that lane untouched.
  if Axis <= 0 then
  begin
    Pair(X, Y);
    Exit(0);
  end;
  case Axis of
    1: begin Pair(X, Z); Result := X end;
    2: begin Pair(Y, Z); Result := Y end;
    3: begin Around(X, Y, Z); Result := Z end;
    4: begin Around(X, Z, Y); Result := Z end;
  else
    Around(Y, Z, X);
    Result := Z;
  end;
end;

function ApplyIntegerRotations(var X, Y, Z: Double; P: Pointer; RotateC: Boolean): Double;
begin
  Result := RotateIntegerPower(X, Y, Z, OptionI(P, 16), OptionI(P, 20), RotateC);
  if OptionI(P, 24) <> 0 then
    Result := RotateIntegerPower(X, Y, Z, OptionI(P, 28), OptionI(P, 32), RotateC);
  if OptionI(P, 36) <> 0 then
    Result := RotateIntegerPower(X, Y, Z, OptionI(P, 40), OptionI(P, 44), RotateC);
end;

procedure NativeGenIntPower(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  N: Integer;
  R2, R, Scale, Magnitude, Upper: Double;
begin
  P := It^.PVar;
  N := OptionI(P, 12);
  R2 := Sqr(z) + (Sqr(x) + Sqr(y));
  R := Sqrt(R2);
  Scale := 1 / R;
  Magnitude := R2;
  if N >= 4 then
  begin
    Magnitude := Sqr(Magnitude);
    if N >= 8 then Magnitude := Sqr(Magnitude);
    if (N >= 10) or (N in [6,7]) then Magnitude := Magnitude * R2;
  end;
  if Odd(N) then Magnitude := Magnitude * R;
  x := x * Scale;
  y := y * Scale;
  z := z * Scale;
  Upper := ApplyIntegerRotations(x, y, z, P, False);
  x := x * Magnitude + It^.J1;
  y := y * Magnitude + It^.J2;
  z := z * Magnitude * OptionD(P, 52) + It^.J3;
  StoreFormulaXMM(It, x, y, z, Upper);
end;

procedure NativeIntPowRotateC(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  R, Scale, Upper: Double;
begin
  P := It^.PVar;
  R := Sqrt(Sqr(It^.J3) + (Sqr(It^.J1) + Sqr(It^.J2)));
  Scale := 1 / R;
  It^.J1 := It^.J1 * Scale;
  It^.J2 := It^.J2 * Scale;
  It^.J3 := It^.J3 * Scale;
  if OptionI(P, 12) <> 0 then ExchangeStockAxes(It^.J1, It^.J2);
  Upper := ApplyIntegerRotations(It^.J1, It^.J2, It^.J3, P, True);
  It^.J1 := It^.J1 * R;
  It^.J2 := It^.J2 * R;
  It^.J3 := It^.J3 * R * OptionD(P, 52);
  StoreFormulaXMM(It, It^.J1, It^.J2, It^.J3, Upper);
end;
