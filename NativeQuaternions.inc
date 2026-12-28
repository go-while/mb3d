// The stock quaternion routines take the first component as the scalar.
// Keep the original accumulation order and the special real-axis cases.
function ImaginaryLength(Y, Z, W: Double): Double; inline;
begin
  Result := Sqr(W) + Sqr(Y) + Sqr(Z);
  if (Result < 1e-270) and ((W <> 0) or (Y <> 0) or (Z <> 0)) then
    Result := Sqrt(Sqr(W * 1e160) + Sqr(Y * 1e160) + Sqr(Z * 1e160)) / 1e160
  else Result := Sqrt(Result);
end;

procedure MultiplyQuaternion(var X, Y, Z, W: Double; P: Pointer);
var A, B, C, D, NX, NY, NZ: Double;
begin
  A := OptionD(P, 16); B := OptionD(P, 24);
  C := OptionD(P, 32); D := OptionD(P, 40);
  NX := X*A - Y*B - Z*C - W*D;
  NY := X*B + Y*A + Z*D - W*C;
  NZ := X*C - Y*D + Z*A + W*B;
  W  := X*D + Y*C - Z*B + W*A;
  X := NX; Y := NY; Z := NZ;
end;

procedure AddQuaternion(var X, Y, Z, W: Double; P: Pointer);
begin
  X := X + OptionD(P, 16);
  Y := Y + OptionD(P, 24);
  Z := Z + OptionD(P, 32);
  W := W + OptionD(P, 40);
end;

{$push}
{$asmmode intel}
// Use the stock fractional exponent operation also at zero, where a
// generic integer-power fast path would silently change the result.
function StockLogPower(Base, Exponent: Double): Double;
var Value: Double;
    SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld Exponent; fld Base; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp; fscale
    fstp Value; fstp st(0)
    fnclex; fldcw SavedCW
  end;
  Result := Value;
end;

// The radius can be much smaller than the square root of the smallest
// Double. Keep the norm and scale in the x87 exponent range through each
// component multiply. Only the four results are rounded to Double.
procedure QuaternionExp(var X, Y, Z, W: Double);
var
  A, B, C, D, Limit: Double;
  SavedCW, TargetCW: Word;
begin
  A := X; B := Y; C := Z; D := W;
  Limit := 1e-200;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld D; fmul st(0),st(0); fld B; fmul st(0),st(0); faddp
    fld C; fmul st(0),st(0); faddp; fsqrt
    fld st(0); fsincos
    fnstsw ax; test ah,4; jnz @Outside
    fld A; fldl2e; fmulp
    fld1; fld st(1); fprem; f2xm1; faddp; fscale
    fstp st(1)
    fld st(0); fmul st(0),st(2); fstp A
    fmul st(0),st(2)
    fld st(3); fld Limit; fcompp; fnstsw ax; test ah,$41; jz @Scaled
    fdiv st(0),st(3)
  @Scaled:
    fld B; fmul st(0),st(1); fstp B
    fld C; fmul st(0),st(1); fstp C
    fmul D; fstp D
    fstp st(0); fstp st(0); fstp st(0)
    jmp @Done
  @Outside:
    // Out-of-range FSINCOS leaves its argument on the stack, no cosine.
    fstp st(0); fstp st(0)
    fldz; fldz; fdivp; fst A; fst B; fst C; fstp D
  @Done:
    fnclex; fldcw SavedCW
  end ['rax'];
  X := A; Y := B; Z := C; W := D;
end;

procedure QuaternionLog(var X, Y, Z, W: Double);
var
  A, B, C, D, Limit, Half, Fallback: Double;
  SavedCW, TargetCW: Word;
begin
  A := X; B := Y; C := Z; D := W;
  Limit := 1e-200;
  Half := 0.5;
  Fallback := 460;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld D; fmul st(0),st(0); fld B; fmul st(0),st(0); faddp
    fld C; fmul st(0),st(0); faddp; fsqrt
    ftst; fnstsw ax; test ah,$40; jnz @RealAxis
    fld st(0); fld A; fpatan; fdiv st(0),st(1)
    fld A; fmul st(0),st(0); fld st(2); fmul st(0),st(0); faddp
    fld Limit; fcomp st(1); fnstsw ax; test ah,$41; jz @Small
    fldln2; fxch st(1); fyl2x; fmul Half
    jmp @Components
  @Small:
    fstp st(0); fld Fallback
  @Components:
    fstp A
    fld B; fmul st(0),st(1); fstp B
    fld C; fmul st(0),st(1); fstp C
    fmul D; fstp D; fstp st(0)
    jmp @Done
  @RealAxis:
    fstp st(0)
    fld Limit; fcomp A; fnstsw ax; test ah,$41; jz @SmallReal
    fldln2; fld A; fyl2x; fstp A
    jmp @Done
  @SmallReal:
    fld Fallback; fstp A
  @Done:
    fnclex; fldcw SavedCW
  end ['rax'];
  X := A; Y := B; Z := C; W := D;
end;
{$pop}

procedure NativeExp4D(var x, y, z, w: Double; It: TPIteration3D);
begin
  QuaternionExp(x, y, z, w);
end;

procedure NativeLog4D(var x, y, z, w: Double; It: TPIteration3D);
begin
  QuaternionLog(x, y, z, w);
end;

procedure NativeQuatPow(var x, y, z, w: Double; It: TPIteration3D);
var P: Pointer;
    S: Double;
begin
  P := It^.PVar;
  QuaternionLog(x, y, z, w);
  x := x * OptionD(P, 48);
  y := y * OptionD(P, 56);
  z := z * OptionD(P, 64);
  w := w * OptionD(P, 72);
  MultiplyQuaternion(x, y, z, w, P);
  QuaternionExp(x, y, z, w);
  S := OptionD(P, 80);
  x := x + It^.J1 * S;
  y := y + It^.J2 * S;
  z := z + It^.J3 * S;
end;

{$push}
{$asmmode intel}
procedure Nativesetw(var x, y, z, w: Double; It: TPIteration3D);
var
  Partial: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,w
    cmp dword ptr [r10-12],0; je @Linear

    // Weight each power in x87 range, even for zero weights. Stock
    // stores only the weighted X and the X+Y partial sum as Doubles.
    fld qword ptr [r10-20]; fld qword ptr [rcx]; fabs; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fxch st(1); fstp st(0)
    fmul qword ptr [r10-28]; fstp Partial
    fld qword ptr [r10-20]; fld qword ptr [rdx]; fabs; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fxch st(1); fstp st(0)
    fmul qword ptr [r10-36]; fadd Partial; fstp Partial
    fld qword ptr [r10-20]; fld qword ptr [r8]; fabs; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fxch st(1); fstp st(0)
    fmul qword ptr [r10-44]; fadd Partial
    fld qword ptr [r10-28]; fadd qword ptr [r10-36]; fadd qword ptr [r10-44]
    fdivp

    // The final power uses the signed quotient and exponent K / 1.
    fld qword ptr [r10-20]; fld1; fdivp; fxch st(1); fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fxch st(1); fstp st(0)
    jmp @Store
  @Linear:
    fld qword ptr [rcx]; fmul qword ptr [r10-28]
    fld qword ptr [rdx]; fmul qword ptr [r10-36]
    fld qword ptr [r8]; fmul qword ptr [r10-44]
    faddp; faddp
    fld qword ptr [r10-28]; fadd qword ptr [r10-36]; fadd qword ptr [r10-44]
    fdivp
  @Store:
    fst qword ptr [r9]
    fstp qword ptr [rax+TIteration3Dext.J4-TIteration3Dext.C1]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;
{$pop}

{$push}
{$asmmode intel}
procedure NativeSin4Dplus(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,w

    fld qword ptr [rcx]; fadd qword ptr [r10-16]; fstp qword ptr [rcx]
    fld qword ptr [rdx]; fadd qword ptr [r10-24]; fstp qword ptr [rdx]
    fld qword ptr [r8];  fadd qword ptr [r10-32]; fstp qword ptr [r8]
    fld qword ptr [r9];  fadd qword ptr [r10-40]; fstp qword ptr [r9]
    fld qword ptr [r9]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp
    fld qword ptr [r8]; fmul st(0),st(0); faddp; fsqrt

    // Stock AND clears carry before JC, so even R = 0 takes this path.
    fld qword ptr [rcx]; fsincos
    fnstsw ax; test ah,4; jz @Hyperbolic
    // C2 leaves x,R. Supply the indefinite value for the missing ST(2)
    // below those two operands without reading past our stack.
    fldz; fldz; fdivp; fxch st(2); fxch st(1)
  @Hyperbolic:
    // cos(x), sin(x), R. Keep exp(R) in the x87 exponent range.
    fld st(2); fldl2e; fmulp
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fstp st(1)
    fld st(0); fld1; fld st(1); fdivp; fchs; faddp; fmul qword ptr [r10]
    fld st(1); fld1; fld st(1); fdivp; faddp; fmul qword ptr [r10]
    fstp st(2)
    // sinh(R), cosh(R), cos(x), sin(x), R
    fld st(3); fmul st(0),st(2); fstp qword ptr [rcx]
    fld st(2); fmul st(0),st(1); fdiv st(0),st(5)
    fstp st(1); fstp st(1); fstp st(1); fstp st(1); fstp st(1)
    fld qword ptr [rdx]; fmul st(0),st(1); fstp qword ptr [rdx]
    fld qword ptr [r8]; fmul st(0),st(1); fstp qword ptr [r8]
    fld qword ptr [r9]; fmul st(0),st(1); fstp qword ptr [r9]
    fstp st(0)

    // All four component stores precede the final scale.
    fld qword ptr [rcx]; fmul qword ptr [r10-48]; fstp qword ptr [rcx]
    fld qword ptr [rdx]; fmul qword ptr [r10-48]; fstp qword ptr [rdx]
    fld qword ptr [r8];  fmul qword ptr [r10-48]; fstp qword ptr [r8]
    fld qword ptr [r9];  fmul qword ptr [r10-48]; fstp qword ptr [r9]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;
{$pop}

procedure NativeTanh4D(var x, y, z, w: Double; It: TPIteration3D);
var P: Pointer;
    A, B, K, M: Double;
begin
  P := It^.PVar;
  MultiplyQuaternion(x, y, z, w, P);
  QuaternionExp(x, y, z, w);
  A := x + 1; B := x - 1;
  // Both the numerator and denominator are homogeneous quadratics.
  if (Abs(A) > 1e150) or (Abs(y) > 1e150) or
     (Abs(z) > 1e150) or (Abs(w) > 1e150) then
  begin
    A := A * 1e-150; B := B * 1e-150;
    y := y * 1e-150; z := z * 1e-150; w := w * 1e-150;
  end;
  K := 1 / (Sqr(w) + Sqr(y) + Sqr(z) + Sqr(A));
  M := OptionD(P, 48);
  x := K * (A*B + Sqr(y) + Sqr(z) + Sqr(w)) * M;
  y := K * (A*y - B*y) * M;
  z := K * (A*z - B*z) * M;
  w := K * (A*w - B*w) * M;
end;

{$push}
{$asmmode intel}
procedure NativeAtan4D(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,w

    fld qword ptr [rcx]; fadd qword ptr [r10-16]; fstp qword ptr [rcx]
    fld qword ptr [rdx]; fadd qword ptr [r10-24]; fstp qword ptr [rdx]
    fld qword ptr [r8];  fadd qword ptr [r10-32]; fstp qword ptr [r8]
    fld qword ptr [r9];  fadd qword ptr [r10-40]; fstp qword ptr [r9]
    fld qword ptr [r9]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp
    fld qword ptr [r8]; fmul st(0),st(0); faddp; fsqrt

    // C0 clear means limit >= R (ordered). FTST uses C3 alone, so
    // both zero and unordered x reach the second radius check.
    fld st(0); fld qword ptr [r10+8]; fcompp
    fnstsw ax; test ah,1; jz @RealAxis
    fld qword ptr [rcx]; ftst; fnstsw ax; fstp st(0)
    test ah,$40; jz @General
    fld st(0); fld1; fchs; faddp; fabs
    fld qword ptr [r10+8]; fcompp
    fnstsw ax; test ah,1; jz @RealAxis
  @General:
    // Subtract the two FPATAN results before either is stored.
    fld st(0); fchs; fld1; faddp; fld qword ptr [rcx]; fxch st(1); fpatan
    fld st(1); fld1; faddp; fld qword ptr [rcx]; fchs; fxch st(1); fpatan
    fchs; faddp; fmul qword ptr [r10]

    fld st(1); fld1; faddp; fmul st(0),st(0)
    fld qword ptr [rcx]; fmul st(0),st(0); faddp
    fld st(2); fchs; fld1; faddp; fmul st(0),st(0)
    fld qword ptr [rcx]; fmul st(0),st(0); faddp
    fdivp; fldln2; fxch st(1); fyl2x
    fmul qword ptr [r10+16]; fdiv st(0),st(2)

    // Log factor, half-angle difference, R. Scale each input first.
    fld st(1); fmul qword ptr [r10-48]; fstp qword ptr [rcx]
    fld qword ptr [rdx]; fmul qword ptr [r10-48]; fmul st(0),st(1); fstp qword ptr [rdx]
    fld qword ptr [r8]; fmul qword ptr [r10-48]; fmul st(0),st(1); fstp qword ptr [r8]
    fld qword ptr [r9]; fmul qword ptr [r10-48]; fmul st(0),st(1); fstp qword ptr [r9]
    fstp st(0); fstp st(0); fstp st(0)
    jmp @Done
  @RealAxis:
    // The shortcut leaves the shifted imaginary components unscaled.
    fstp st(0); fld qword ptr [rcx]; fld1; fpatan; fstp qword ptr [rcx]
  @Done:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;
{$pop}

procedure MagnetSquare(X, Y, Z, ZScale: Double; out XR, YR, ZR: Double);
var
  RR, F: Double;
begin
  RR := Sqr(X) + Sqr(Y);
  F := 1 - Sqr(Z) / RR;
  XR := (Sqr(X) - Sqr(Y)) * F;
  YR := X * Y * 2 * F;
  ZR := Sqrt(RR) * Z * 2 * ZScale;
end;

procedure NativeMagnet4D(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, D, E, F, Length2, R1, R2, T, ZScale, Up, Down, Shift: Double;
begin
  P := It^.PVar;
  ZScale := OptionD(P, 16);
  Up := OptionD(P, 24);
  Down := OptionD(P, 32);
  Shift := OptionD(P, 40);
  if (OptionI(P, 44) <> 0) and (It^.bFirstIt = 0) then
  begin
    x := 0; y := 0;
    A := 0; B := 0; C := z;
    Inc(It^.bFirstIt);
  end
  else MagnetSquare(x, y, z, ZScale, A, B, C);
  A := A + It^.J1 * Up + Shift;
  B := B + It^.J2 * Up;
  C := C + It^.J3 * Up;
  D := x * 2 + (Shift - 1) + It^.J1 * Down;
  E := y * 2 + It^.J2 * Down;
  F := z * 2 * ZScale + It^.J3 * Down;
  Length2 := Sqr(D) + (Sqr(E) + Sqr(F));
  R1 := Sqrt(Sqr(A) + Sqr(B));
  R2 := Sqrt(Sqr(D) + Sqr(E));
  z := (R2 * C - R1 * F) / Length2 * ZScale;
  T := (C * F / R1 / R2 + 1) / Length2;
  x := (A * D + B * E) * T;
  y := (B * D - A * E) * T;
  MagnetSquare(x, y, z, ZScale, x, y, z);
  w := 1 / (Sqr(x - 1) + (Sqr(y) + Sqr(z)));
end;

{$push}
{$asmmode intel}
procedure Nativecoordvspow(var x, y, z, w: Double; It: TPIteration3D);
var
  A, B, C, Radius, Magnitude, CosU, SinU, CosV, SinV: Double;
  SavedCW, TargetCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    mov rcx,x; mov rdx,y; mov r8,z

    // Accumulate in three Double slots. Inputs stay live through Exp3D.
    cmp dword ptr [r10-12],0; jne @Power
    fldz; fst A; fst B; fstp C
    jmp @Cylindric
  @Power:
    // Only ordered equality with one or zero skips the power.
    fld qword ptr [r10-20]; fld1; fcompp
    fnstsw ax; and ah,$41; cmp ah,$40; je @Linear
    fld qword ptr [r10-20]; fldz; fcompp
    fnstsw ax; and ah,$41; cmp ah,$40; je @Linear

    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0)
    fld qword ptr [r8]; fmul st(0),st(0); faddp; faddp; fsqrt
    // FYL2X consumes the live radius. The angle uses its Double copy.
    fst Radius; fld qword ptr [r10-20]; fxch st(1); fabs; fyl2x
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fstp st(1)
    fstp Magnitude
    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan; fmul qword ptr [r10-20]
    fld qword ptr [r8]; fdiv Radius
    fld st(0); fmul st(0),st(0); fchs; fld1; faddp; fsqrt
    fld1; faddp; fxch st(1); fpatan; fadd st(0),st(0); fmul qword ptr [r10-20]

    // V sits above U. On C2 the two stock stores consume V and U,
    // leaving no angle for the next pair. Model the empty reads with
    // masked 0/0 (indefinite) without underflowing the caller's stack.
    fsincos; fnstsw ax; test ah,4; jz @PowerV
    fstp CosV; fstp SinV
    fldz; fldz; fdivp; fst CosU; fstp SinU
    jmp @PowerProducts
  @PowerV:
    fstp CosV; fstp SinV
    fsincos; fnstsw ax; fstp CosU; test ah,4; jz @PowerU
    fldz; fldz; fdivp
  @PowerU:
    fstp SinU
  @PowerProducts:
    fld Magnitude; fmul CosU; fmul CosV
    fimul dword ptr [r10-12]; fmul qword ptr [r10]; fstp A
    fld Magnitude; fmul SinU; fmul CosV
    fimul dword ptr [r10-12]; fmul qword ptr [r10]; fstp B
    fld Magnitude; fmul SinV
    fimul dword ptr [r10-12]; fmul qword ptr [r10]; fstp C
    jmp @Cylindric
  @Linear:
    fld qword ptr [rcx]; fimul dword ptr [r10-12]; fmul qword ptr [r10]; fstp A
    fld qword ptr [rdx]; fimul dword ptr [r10-12]; fmul qword ptr [r10]; fstp B
    fld qword ptr [r8]; fimul dword ptr [r10-12]; fmul qword ptr [r10]; fstp C

  @Cylindric:
    cmp dword ptr [r10-24],0; je @Spheric
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp; fsqrt
    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan
    fimul dword ptr [r10-24]; fmul qword ptr [r10]; fadd B; fstp B
    fimul dword ptr [r10-24]; fmul qword ptr [r10]; fadd A; fstp A

  @Spheric:
    cmp dword ptr [r10-28],0; je @InverseCylindric
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp
    fld qword ptr [r8]; fmul st(0),st(0); fadd st(0),st(1); fsqrt
    fxch st(1); fsqrt; fld qword ptr [r8]; fpatan
    fld qword ptr [rdx]; fld qword ptr [rcx]; fpatan
    fimul dword ptr [r10-28]; fmul qword ptr [r10]; fadd C; fstp C
    fimul dword ptr [r10-28]; fmul qword ptr [r10]; fadd B; fstp B
    fimul dword ptr [r10-28]; fmul qword ptr [r10]; fadd A; fstp A

  @InverseCylindric:
    cmp dword ptr [r10-32],0; je @InverseSpheric
    fld qword ptr [rcx]; fld qword ptr [rdx]; fcos; fmulp
    fld qword ptr [rcx]; fld qword ptr [rdx]; fsin; fmulp
    fimul dword ptr [r10-32]; fmul qword ptr [r10]; fadd B; fstp B
    fimul dword ptr [r10-32]; fmul qword ptr [r10]; fadd A; fstp A

  @InverseSpheric:
    cmp dword ptr [r10-36],0; je @Exp3D
    // Keep both pairs in registers. On C2 pad *below* all live values
    // to retain the stock stack indices even when only z is out of range.
    fld qword ptr [rdx]; fsincos; fnstsw ax; test ah,4; jz @AngleZ
    fldz; fldz; fdivp; fxch st(1)
  @AngleZ:
    fld qword ptr [r8]; fsincos; fnstsw ax; test ah,4; jz @Project
    fldz; fldz; fdivp; fxch st(3); fxch st(2); fxch st(1)
  @Project:
    // cos(z), sin(z), cos(y), sin(y). The two xy products round
    // differently: (sin(y)*cos(z))*x versus (sin(z)*x)*sin(y).
    fxch st(2); fmul qword ptr [rcx]
    fimul dword ptr [r10-36]; fmul qword ptr [r10]; fadd C; fstp C
    fxch st(2); fmul st(1),st(0); fxch st(1); fmul qword ptr [rcx]
    fxch st(2); fxch st(1); fmul qword ptr [rcx]; fmulp
    fimul dword ptr [r10-36]; fmul qword ptr [r10]; fadd B; fstp B
    fimul dword ptr [r10-36]; fmul qword ptr [r10]; fadd A; fstp A

  @Exp3D:
    cmp dword ptr [r10-40],0; je @Store
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp; fsqrt
    // Reuse Radius for T = z / hypot(x,y). Only the first exponential
    // uses the register T. Both angles and the second exp reload it.
    fld qword ptr [r8]; fdivrp st(1),st(0); fst Radius
    fmul qword ptr [rdx]; fchs; fadd qword ptr [rcx]; fldl2e; fmulp
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fstp st(1)
    fmul qword ptr [r10+8]; fstp Magnitude

    fld Radius; fmul qword ptr [rcx]; fadd qword ptr [rdx]
    fsincos; fnstsw ax; fstp CosU; test ah,4; jz @ExpU
    fldz; fldz; fdivp
  @ExpU:
    fstp SinU
    fld Radius; fmul qword ptr [rcx]; fsub qword ptr [rdx]
    fsincos; fnstsw ax; fstp CosV; test ah,4; jz @ExpV
    fldz; fldz; fdivp
  @ExpV:
    fstp SinV

    fld Radius; fmul qword ptr [rdx]; fadd st(0),st(0); fldl2e; fmulp
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fstp st(1)
    fstp Radius
    fld Radius; fmul CosV; fadd CosU; fmul Magnitude
    fimul dword ptr [r10-40]; fmul qword ptr [r10]; fadd A; fstp A
    fld Radius; fmul SinV; fchs; fadd SinU; fmul Magnitude
    fimul dword ptr [r10-40]; fmul qword ptr [r10]; fadd B; fstp B

    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp; fsqrt; fldl2e; fmulp
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fstp st(1)
    fld qword ptr [r8]; fsin; fmulp
    fimul dword ptr [r10-40]; fmul qword ptr [r10]; fadd C; fstp C
  @Store:
    fld C; fstp qword ptr [r8]
    fld B; fstp qword ptr [rdx]
    fld A; fstp qword ptr [rcx]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r10'];
end;
{$pop}

procedure BarnsleyPair(var A, B: Double; P: Pointer; ModeOffset: PtrUInt);
var
  T: Double;
begin
  if OptionI(P, ModeOffset) <> 0 then B := -B;
  if OptionI(P, ModeOffset + 4) <> 0 then
  begin
    T := A;
    A := B;
    B := T;
  end;
end;

procedure StockBarnsley4(var x, y, z, w: Double; It: TPIteration3D;
  Weighted, Commutative: Boolean);
var
  P: Pointer;
  JX, JY: Double;
  A, B, C, D, DX, DY, DZ, DW, WAdd, JZ, JW, Cut, TestValue, Scale: Extended;
  Tent, Reflect: Boolean;
begin
  P := It^.PVar;
  DX := OptionD(P, 16);
  DY := OptionD(P, 24);
  DZ := OptionD(P, 32);
  DW := OptionD(P, 40);
  WAdd := OptionD(P, 48);
  JX := It^.J1;
  JY := It^.J2;
  JZ := It^.J3;
  JW := ExtIteration(It)^.J4;
  Tent := False;
  TestValue := x;
  if Weighted then
  begin
    TestValue := Extended(x) * JY * OptionD(P, 56) +
                 Extended(y) * JX * OptionD(P, 64);
    Cut := OptionD(P, 72);
  end
  else
  begin
    Tent := OptionI(P, 68) <> 0;
    if Tent then
      Cut := Sqrt(Sqr(DX) + Sqr(DY) + Sqr(DZ) + Sqr(DW)) * PDouble(P)[0]
    else
      Cut := OptionD(P, 56);
  end;

  // AND AH,$41 followed by JA takes the subtract path on ties or unordered.
  Reflect := not (Cut > TestValue);
  if Tent then
  begin
    Scale := PDouble(P)[1];
    if Reflect then
    begin
      x := (DX - x) * Scale;
      y := (DY - y) * Scale;
      z := (DZ - z) * Scale;
      w := (DW - w + WAdd) * Scale;
    end
    else
    begin
      x := x * Scale;
      y := y * Scale;
      z := z * Scale;
      w := w * Scale + WAdd;
    end;
  end
  else if Reflect then
  begin
    x := x - DX;
    y := y - DY;
    z := z - DZ;
    w := w - DW + WAdd;
  end
  else
  begin
    x := x + DX;
    y := y + DY;
    z := z + DZ;
    w := w + DW + WAdd;
  end;

  // Only the reflected branch of the unweighted formulas changes the pair.
  if Reflect and not Weighted then BarnsleyPair(JX, JY, P, 60);
  A := x;
  B := y;
  C := z;
  D := w;
  if Commutative then
  begin
    w := D * JX + C * JY + B * JZ + A * JW;
    z := C * JX - D * JY + A * JZ - B * JW;
    y := B * JX + A * JY - D * JZ - C * JW;
    x := A * JX - B * JY - C * JZ + D * JW;
  end
  else
  begin
    w := A * JW + B * JZ - C * JY + D * JX;
    z := A * JZ - B * JW + C * JX + D * JY;
    y := A * JY + B * JX + C * JW - D * JZ;
    x := A * JX - B * JY - C * JZ - D * JW;
  end;
end;

procedure NativeBarnsley24Dc(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockBarnsley4(x, y, z, w, It, True, True);
end;

procedure NativeBarnsley24Dnc(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockBarnsley4(x, y, z, w, It, True, False);
end;

procedure NativeBarnsley4Dc(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockBarnsley4(x, y, z, w, It, False, True);
end;

procedure NativeBarnsley4Dnc(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockBarnsley4(x, y, z, w, It, False, False);
end;

procedure NativeBarnsley4Dc2(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, D, JR, JI: Double;
  Half: Extended;

  procedure ShiftPair(var U, V: Double; DeltaOffset, CutOffset: PtrUInt);
  begin
    if OptionD(P, CutOffset) > U then
    begin
      U := Extended(U) + OptionD(P, DeltaOffset);
      V := Extended(V) + OptionD(P, DeltaOffset + 8);
    end
    else
    begin
      U := Extended(U) - OptionD(P, DeltaOffset);
      V := Extended(V) - OptionD(P, DeltaOffset + 8);
    end;
  end;

begin
  P := It^.PVar;
  A := Extended(x) - w;
  B := Extended(y) + z;
  C := Extended(x) + w;
  D := Extended(y) - z;
  ShiftPair(A, B, 16, 56);
  ShiftPair(C, D, 32, 64);
  JR := It^.J1;
  JI := It^.J2;
  BarnsleyPair(JR, JI, P, 68);
  x := Extended(A) * JR - Extended(B) * JI;
  y := Extended(A) * JI + Extended(B) * JR;
  JR := It^.J3;
  JI := ExtIteration(It)^.J4;
  BarnsleyPair(JR, JI, P, 68);
  z := Extended(C) * JR - Extended(D) * JI;
  // The second imaginary product loads the newly stored x at $13C.
  w := Extended(x) * JI + Extended(D) * JR + OptionD(P, 48);
  A := x;
  B := y;
  C := z;
  D := w;
  Half := PDouble(P)[0];
  x := (Extended(A) + C) * Half;
  y := (Extended(B) + D) * Half;
  z := (Extended(B) - D) * Half;
  w := (-Extended(A) + C) * Half;
end;

// Each intermediate square is rounded to four Doubles. The final square
// and Julia addition are exactly those of Makin4D p2a in Native4D.inc.
procedure MakinSquare4(var x, y, z, w: Double);
var
  A, B, AB, S, T, Factor, NextZ, NextW: Extended;
begin
  NextZ := Extended(x) * z - Extended(y) * w;
  NextZ := NextZ + NextZ;
  NextW := Extended(x) * w + Extended(y) * z;
  NextW := NextW + NextW;
  S := Sqr(Extended(x)) + Sqr(Extended(y));
  T := Sqr(Extended(z)) + Sqr(Extended(w));
  if T >= S then
  begin
    Factor := S / T - 1;
    A := z;
    B := w;
  end
  else
  begin
    Factor := -(T / S) + 1;
    A := x;
    B := y;
  end;
  AB := A * B;
  y := (AB + AB) * Factor;
  x := (Sqr(A) - Sqr(B)) * Factor;
  w := NextW;
  z := NextZ;
end;

procedure NativeMakin4Dp4a(var x, y, z, w: Double; It: TPIteration3D);
begin
  MakinSquare4(x, y, z, w);
  NativeMakin4Dp2a(x, y, z, w, It);
end;

procedure NativeMakin4Dp8a(var x, y, z, w: Double; It: TPIteration3D);
begin
  MakinSquare4(x, y, z, w);
  NativeMakin4Dp4a(x, y, z, w, It);
end;

function StockPower4(P: Pointer): Integer;
begin
  Result := OptionI(P, 20);
  // Power 1 also executes the first product. Out of range defaults to 2.
  if (Result < 2) or (Result > 16) then Result := 2;
end;

procedure Nativehyperd1(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Power: Integer;
  A, B, C, D: Double;
  U, V, S, T, ZW, YW, YZ, NX, NY, NZ, NW: Extended;
begin
  P := It^.PVar;
  Power := StockPower4(P);
  ZW := OptionD(P, 28);
  YW := OptionD(P, 36);
  YZ := OptionD(P, 44);
  U := x;
  V := y;
  S := z;
  T := w;
  A := x;
  B := y;
  C := z;
  D := T + OptionD(P, 16);
  repeat
    NX := U * A - V * B - (S * C + T * D) + (S * D + T * C) * ZW;
    NY := U * B + V * A;
    NZ := U * C + S * A + (V * D + T * B) * YW;
    NW := U * D + T * A + (V * C + S * B) * YZ;
    Dec(Power);
    if Power = 1 then Break;
    D := NW;
    C := NZ;
    B := NY;
    A := NX;
  until False;
  w := NW + ExtIteration(It)^.J4;
  z := NZ + It^.J3;
  y := NY + It^.J2;
  x := NX + It^.J1;
end;

procedure NativePGbulb(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Power: Integer;
  A, B, C, D, CosTheta, SinTerm: Double;
  U, V, Norm, ZW, NX, NY, NZ, NW: Extended;
begin
  P := It^.PVar;
  Power := StockPower4(P);
  A := x;
  B := y;
  C := z;
  D := Extended(w) + OptionD(P, 16);
  if OptionI(P, 24) <> 0 then
  begin
    U := It^.J1;
    V := It^.J2;
  end
  else
  begin
    U := x;
    V := y;
  end;
  Norm := Sqr(U) + Sqr(V);
  CosTheta := (Sqr(U) - Sqr(V)) / Norm;
  // Both angle paths store U*V/Norm without a factor of two.
  SinTerm := U * V / Norm;
  repeat
    ZW := Extended(C) * w + Extended(D) * z;
    NX := Extended(A) * x - Extended(B) * y - Extended(CosTheta) * C * z
      + ZW * SinTerm + Extended(CosTheta) * D * w;
    NY := Extended(A) * y + Extended(B) * x - Extended(SinTerm) * C * z
      - ZW * CosTheta + Extended(SinTerm) * D * w;
    NZ := Extended(A) * z + Extended(C) * x - Extended(B) * w - Extended(D) * y;
    NW := Extended(A) * w + Extended(D) * x + Extended(B) * z + Extended(C) * y;
    Dec(Power);
    if Power = 1 then Break;
    D := NW;
    C := NZ;
    B := NY;
    A := NX;
  until False;
  w := NW + ExtIteration(It)^.J4;
  z := NZ + It^.J3;
  y := NY + It^.J2;
  x := NX + It^.J1;
end;

procedure NativeQuadrayBrot(var x, y, z, w: Double; It: TPIteration3D);
var
  A, B, C, XX, YY, ZZ, WW, WZ, XY: Extended;
begin
  A := It^.J1;
  B := It^.J2;
  C := It^.J3;
  XX := Sqr(Extended(x));
  YY := Sqr(Extended(y));
  ZZ := Sqr(Extended(z));
  WW := Sqr(Extended(w));
  WZ := Extended(w) * z;
  WZ := WZ + WZ;
  XY := Extended(x) * y;
  XY := XY + XY;
  w := Abs(A - B - C) - ZZ + WW + XY;
  z := Abs(-A + B - C) + ZZ - WW + XY;
  y := Abs(-A - B + C) + YY - XX + WZ;
  x := Abs(A + B + C) + XX - YY + WZ;
end;

type
  TStockBethKind = (bk1241, bk2422, bk1661dual);

procedure StockBeth4(var x, y, z, w: Double; It: TPIteration3D; Kind: TStockBethKind);
type
  TPowers = record
    Square, Fourth: Double;
  end;
var
  K: PDouble;
  PX, PY, PZ, PW: TPowers;
  JW, WAdd: Extended;

  procedure Powers(V: Extended; out R: TPowers);
  begin
    R.Square := Sqr(V);
    R.Fourth := Sqr(Extended(R.Square));
  end;

  // The other three coordinates appear in cyclic order for each component.
  function Component(V: Extended; const A, B, C, D: TPowers): Extended;
  var
    A2, B2, C2, D2, A4, B4, C4, D4: Extended;
    Sum2, Sum4, Pairs, Poly: Extended;
  begin
    A2 := A.Square;
    B2 := B.Square;
    C2 := C.Square;
    D2 := D.Square;
    A4 := A.Fourth;
    B4 := B.Fourth;
    C4 := C.Fourth;
    D4 := D.Fourth;
    Sum2 := B2 + C2 + D2;
    Sum4 := B4 + C4 + D4;
    Pairs := B2 * C2 + C2 * D2 + D2 * B2;
    if Kind = bk1661dual then
    begin
      Poly := (B4 * B2 + C4 * C2 + D4 * D2) * K[3]
        + (B4 * C2 + C4 * D2 + D4 * B2
         + B2 * C4 + C2 * D4 + D2 * B4) * K[4];
      Poly := Poly + K[2] * A2 * (Sum4 - Pairs * K[5])
        + K[1] * A4 * Sum2 + K[5] * A4 * A2;
    end
    else
    begin
      if Kind = bk1241 then Poly := Sum4 * K[3] - Pairs * K[4]
      else Poly := Sum4 * K[3] + Pairs * K[4];
      Poly := Poly + K[2] * A2 * Sum2 + K[1] * A4;
    end;
    Result := K[0] * V * Poly;
  end;

begin
  K := It^.PVar;
  Powers(x, PX);
  Powers(y, PY);
  Powers(z, PZ);
  Powers(w, PW);
  x := Component(x, PX, PY, PZ, PW) + It^.J1;
  y := Component(y, PY, PZ, PW, PX) + It^.J2;
  z := Component(z, PZ, PW, PX, PY) + It^.J3;
  JW := ExtIteration(It)^.J4;
  WAdd := OptionD(K, 16);
  if Kind = bk1661dual then
    w := Component(w, PW, PX, PY, PZ) + JW + WAdd
  else
    w := (JW + WAdd) + Component(w, PW, PX, PY, PZ);
end;

procedure NativeBeth1241(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockBeth4(x, y, z, w, It, bk1241);
end;

procedure NativeBeth2422(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockBeth4(x, y, z, w, It, bk2422);
end;

procedure NativeBeth1661dual(var x, y, z, w: Double; It: TPIteration3D);
begin
  StockBeth4(x, y, z, w, It, bk1661dual);
end;
