// The Win32 workers use 53-bit arithmetic with the x87 exponent range.
// In Win64 Pascal, even Extended would narrow that range to Double.
{$push}
{$asmmode intel}

function LowResAxis(V: Double; P: Pointer): Double;
var
  SavedCW, TargetCW: Word;
  Cell: LongInt;
  Value: Double;
begin
  // For t = V * resolution, return (cell + 16*(t-cell)^5) * reciprocal.
  // FIST rounds to the nearest even cell and gives INT_MIN on overflow.
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov r10,P
    fld V; fmul qword ptr [r10-16]
    fist Cell; fisub Cell
    fld st(0); fmul st(0),st(0); fmul st(0),st(0); fmulp
    fmul qword ptr [r10]; fiadd Cell; fmul qword ptr [r10-24]
    fstp Value
    fnclex; fldcw SavedCW
  end ['r10'];
  Result := Value;
end;

procedure Nativeloresmode(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := LowResAxis(x, It^.PVar);
  y := LowResAxis(y, It^.PVar);
  z := LowResAxis(z, It^.PVar);
end;

procedure NativeloresmodeIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  Nativeloresmode(x, y, z, w, It);
end;

procedure Nativeuvc(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
begin
  // FSIN leaves an argument outside its reduction range unchanged.
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rax,It; mov r10,[rax+TIteration3D.PVar]
    mov rcx,x
    fld qword ptr [r10-16]; fadd qword ptr [rcx]; fsin
    fstp qword ptr [rcx]
    fnclex; fldcw SavedCW
  end ['rax','r10','rcx'];
  y := Abs(y - PDouble(It^.PVar)[0]) + PDouble(It^.PVar)[0];
  z := Abs(z);
end;

procedure NativeinvcylIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
begin
  // X is the angle, Y the radius. Multiply before rounding sin and cos.
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y
    fld qword ptr [rcx]; fsincos
    fnstsw ax; test ah,4; jz @Pair
    // Out of range FSINCOS leaves just the angle. Model the missing
    // sine as indefinite without underflowing the caller's x87 stack.
    fldz; fdiv st(0),st(0); fxch st(1)
  @Pair:
    fld qword ptr [rdx]; fmul st(2),st(0); fmulp
    fstp qword ptr [rdx]; fstp qword ptr [rcx]
    fnclex; fldcw SavedCW
  end ['rcx','rdx','rax'];
end;

procedure Nativemurl(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;
  V, ScaledZ, Angle, SinValue, CosValue, Ratio: Double;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,It
    mov r10,[r9+TIteration3D.PVar]
    // U+iV = PreScale * ((x-Dx) + i(y-Dy)). Keep U on the stack.
    // Only the final complex division uses the rounded copy of V.
    fld qword ptr [rcx]; fsub qword ptr [r10-48]; fmul qword ptr [r10-32]
    fld qword ptr [rdx]; fsub qword ptr [r10-56]; fmul qword ptr [r10-32]
    fst V; fld st(1)
    fld qword ptr [r10-24]; fmul qword ptr [r8]; fstp ScaledZ

    // Twice replace Q with 1 + Q^p, first with Order, then its reciprocal.
    // Stack at each pass (top first) is real(Q), imag(Q), U.
    mov r11,-16
  @PowerPass:
    fld st(0); fmul st(0),st(0)
    fld st(2); fmul st(0),st(0); faddp
    fldln2; fxch st(1); fyl2x
    fld qword ptr [r10+r11]; fmul qword ptr [r10]; fmulp
    fldl2e; fmulp
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fstp st(1)
    // The angle, cosine and sine are explicitly narrowed in the stock file.
    fxch st(2); fxch st(1); fpatan; fmul qword ptr [r10+r11]
    fstp Angle; fld Angle; fsincos
    fnstsw ax; test ah,4; jz @Pair
    fldz; fdiv st(0),st(0); fxch st(1)
  @Pair:
    fstp CosValue; fstp SinValue
    fld st(0); fmul SinValue; fxch st(1); fmul CosValue; fld1; faddp
    sub r11,8; cmp r11,-24; je @PowerPass

    // With Q = A+iB, F = 2/(A*A+B*B), form the imaginary component
    // PostScale * (F*(V*A-U*B) - Db), retaining A,B,U for the real part.
    fld st(0); fmul st(0),st(0)
    fld st(2); fmul st(0),st(0); faddp
    fld qword ptr [r10+8]; fdivrp st(1),st(0)
    fld st(1); fmul V; fld st(4); fmul st(0),st(4); fsubp
    fmul st(0),st(1); fsub qword ptr [r10-72]; fmul qword ptr [r10-40]
    // Stack is Y', F, A, B, U. X' = PostScale * (F*(U*A+V*B) - Da).
    fxch st(3); fmul V; fxch st(4); fmulp st(2),st(0)
    fxch st(3); faddp; fmulp st(2),st(0); fxch st(1)
    fsub qword ptr [r10-64]; fmul qword ptr [r10-40]
    fld ScaledZ; fmul qword ptr [r10-32]

    // Ratio = length(original) / length(transformed). The transformed
    // vector is still on the stack, in Z', X', Y' order, before its stores.
    fld qword ptr [rcx]; fmul st(0),st(0)
    fld qword ptr [rdx]; fmul st(0),st(0); faddp
    fld qword ptr [r8]; fmul st(0),st(0); faddp
    fld st(2); fmul st(0),st(0)
    fld st(4); fmul st(0),st(0); faddp
    fld st(2); fmul st(0),st(0); faddp
    fdivp st(1),st(0); fsqrt; fstp Ratio
    fstp qword ptr [r8]; fstp qword ptr [rcx]; fstp qword ptr [rdx]
    fld Ratio; fmul qword ptr [r9+TIteration3D.VaryScale]
    fstp qword ptr [r9+TIteration3D.VaryScale]
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10','r11'];
end;

procedure NativeApolloTetraIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  SavedCW, TargetCW: Word;

  procedure Reflect(var A, B: Double);
  begin
    // The stock comparisons take the exchange path on ties or unordered.
    if not (A > -B) then
    begin
      ExchangeStockAxes(A, B);
      A := -A;
      B := -B;
    end;
  end;

begin
  Reflect(x, y);
  Reflect(x, z);
  Reflect(y, z);
  if not (x > y) then ExchangeStockAxes(x, y);
  if not (x > z) then ExchangeStockAxes(x, z);
  if not (y > z) then ExchangeStockAxes(y, z);
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,It
    mov r10,[r9+TIteration3D.PVar]
    fld qword ptr [rcx]; fadd qword ptr [r10-16]; fst qword ptr [rcx]
    fld qword ptr [rdx]; fadd qword ptr [r10-24]; fst qword ptr [rdx]
    fld qword ptr [r8]; fadd qword ptr [r10-32]; fst qword ptr [r8]
    fldz; fcomp qword ptr [r10-40]; fnstsw ax; test ah,$41; jnz @Invert
    fstp st(0); fstp st(0); fstp st(0)
    jmp @Finish
  @Invert:
    // Divide |Rad| by min(1, max(MinR, (X*X+Z*Z)+Y*Y)). At tiny
    // radii the squared norm and factor may both exceed Double's range.
    fmul st(0),st(0); fxch st(1); fmul st(0),st(0)
    fxch st(2); fmul st(0),st(0); faddp; faddp
    fld qword ptr [r10-48]; fcom st(1); fnstsw ax; test ah,$41; jnz @UseNorm
    fstp st(1); jmp @Clamp
  @UseNorm:
    fstp st(0)
  @Clamp:
    fld1; fcom st(1); fnstsw ax; test ah,$41; jz @UseRadius
    fstp st(1); jmp @Scale
  @UseRadius:
    fstp st(0)
  @Scale:
    fld qword ptr [r10-40]; fabs; fdivrp st(1),st(0)
    fld st(0); fmul qword ptr [rcx]; fstp qword ptr [rcx]
    fld st(0); fmul qword ptr [rdx]; fstp qword ptr [rdx]
    fld st(0); fmul qword ptr [r8]; fstp qword ptr [r8]
    fmul qword ptr [r9+TIteration3D.VaryScale]
    fstp qword ptr [r9+TIteration3D.VaryScale]
  @Finish:
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;
{$pop}
