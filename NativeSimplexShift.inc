// _Simplex3DShift. The worker uses 53-bit precision with the x87 exponent
// range. Keep the unspilled origin and wavelet in 80-bit memory between
// helpers. The other three corners and every sum have Double stores.
{$push}
{$asmmode intel}
{$Q-}
{$R-}
type
  TSimplexWide = packed array[0..9] of Byte;
  TSimplexPoint = packed record
    X, Y, Z: TSimplexWide;
  end;

// Each pair uses a different bias. All lattice arithmetic wraps at 32 bits.
function SimplexPair(U, V, Bias: Cardinal): Cardinal; inline;
begin
  Result := (15359 * U + 16069 * V + Bias) xor $5A5A;
end;

function SimplexBits(V: Cardinal; Shift: Integer): Integer; inline;
begin
  Result := (V shl Shift) and $3FFFFFFF;
end;

// Add weight * dot(gradient, delta) to one channel. The constants at
// P+32 and P+16 convert each 30-bit gradient component to a signed value.
procedure SimplexChannel(var Total: Double; var Delta: TSimplexPoint;
  var Weight: TSimplexWide; P: PDouble; GX, GY, GZ: Integer);
begin
  asm
    mov rcx,Total; mov rdx,Delta; mov r8,Weight; mov r9,P
    fild GX; fmul qword ptr [r9+32]; fadd qword ptr [r9+16]
    fld tbyte ptr [rdx+TSimplexPoint.X]; fmulp
    fild GY; fmul qword ptr [r9+32]; fadd qword ptr [r9+16]
    fld tbyte ptr [rdx+TSimplexPoint.Y]; fmulp; faddp
    fild GZ; fmul qword ptr [r9+32]; fadd qword ptr [r9+16]
    fld tbyte ptr [rdx+TSimplexPoint.Z]; fmulp; faddp
    fld tbyte ptr [r8]; fmulp; fadd qword ptr [rcx]; fstp qword ptr [rcx]
  end ['rcx','rdx','r8','r9'];
end;

procedure SimplexCorner(var Origin: TSimplexPoint; var Sum: TVec3D;
  P: PDouble; I, J, K, Corner, StepX, StepY, StepZ: Integer);
var
  Delta: TSimplexPoint;
  Weight: TSimplexWide;
  Shift, Spill: Double;
  Active: Byte;
  XY, YZ, ZX, HX, HY, HZ: Cardinal;
begin
  if Corner = 0 then Delta := Origin
  else
  begin
    I := I + StepX;
    J := J + StepY;
    K := K + StepZ;
    case Corner of
      1: Shift := P[1];  // 1/6
      2: Shift := P[0];  // 1/3
    else
      // The final corner already includes the unit step in its -1/2.
      Shift := P[2];
      StepX := 0;
      StepY := 0;
      StepZ := 0;
    end;
    asm
      mov rdx,Origin; lea r8,Delta
      fld tbyte ptr [rdx+TSimplexPoint.X]; fadd Shift; fisub StepX
      fstp Spill; fld Spill; fstp tbyte ptr [r8+TSimplexPoint.X]
      fld tbyte ptr [rdx+TSimplexPoint.Y]; fadd Shift; fisub StepY
      fstp Spill; fld Spill; fstp tbyte ptr [r8+TSimplexPoint.Y]
      fld tbyte ptr [rdx+TSimplexPoint.Z]; fadd Shift; fisub StepZ
      fstp Spill; fld Spill; fstp tbyte ptr [r8+TSimplexPoint.Z]
    end ['rdx','r8'];
  end;

  // Only positive t = edge - |delta|^2 contributes. The origin keeps t
  // in a register. The wavelet is t^2 * (B*t + A), with no edge clamp.
  asm
    mov r10,P; lea r8,Delta
    fld tbyte ptr [r8+TSimplexPoint.Y]; fmul st(0),st(0)
    fld tbyte ptr [r8+TSimplexPoint.X]; fmul st(0),st(0); faddp
    fld tbyte ptr [r8+TSimplexPoint.Z]; fmul st(0),st(0); faddp
    fsubr qword ptr [r10-72]
    cmp Corner,0; je @CheckEdge
    fstp Spill; fld Spill
  @CheckEdge:
    ftst; fnstsw ax; test ah,$45; setz Active; jnz @Outside
    fld st(0); fmul st(0),st(0)
    fxch st(1); fmul qword ptr [r10-64]; fadd qword ptr [r10-56]; fmulp
  @Outside:
    lea r8,Weight; fstp tbyte ptr [r8]
  end ['rax','r8','r10'];
  if Active = 0 then Exit;

  XY := SimplexPair(Cardinal(I), Cardinal(J), 7);
  YZ := SimplexPair(Cardinal(J), Cardinal(K), 2);
  ZX := SimplexPair(Cardinal(K), Cardinal(I), 11);
  HX := 77773 * (XY - YZ);
  HY := 77773 * (ZX - XY);
  HZ := 77773 * (YZ - ZX);
  SimplexChannel(Sum[0], Delta, Weight, P,
    SimplexBits(HX, 4), SimplexBits(HY, 0), SimplexBits(HZ, 8));
  SimplexChannel(Sum[1], Delta, Weight, P,
    SimplexBits(HX, 8), SimplexBits(HY, 4), SimplexBits(HZ, 0));
  SimplexChannel(Sum[2], Delta, Weight, P,
    SimplexBits(HX, 0), SimplexBits(HY, 8), SimplexBits(HZ, 4));
end;

procedure NativeSimplex3DShift(var x, y, z, w: Double; It: TPIteration3D);
var
  P: PDouble;
  Origin: TSimplexPoint;
  Sum: TVec3D;
  I, J, K: Integer;
  YLessX, ZLessY, XLessZ: Byte;
  Skewed: Double;
  SavedCW, TargetCW, FloorCW: Word;
begin
  P := It^.PVar;
  Sum := cDVec0;
  asm
    mov TargetCW,$027F; mov FloorCW,$067F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov r10,P
    // Scale and center, then skew by (X+Y+Z)/3.
    fld qword ptr [r8]; fmul qword ptr [r10-24]; fsub qword ptr [r10-48]
    fld qword ptr [rdx]; fmul qword ptr [r10-24]; fsub qword ptr [r10-40]
    fld qword ptr [rcx]; fmul qword ptr [r10-24]; fsub qword ptr [r10-32]
    fld st(0); fadd st(0),st(2); fadd st(0),st(3); fmul qword ptr [r10]
    // Round down for the additions and Double stores as well as FISTP.
    fldcw FloorCW
    fld st(1); fadd st(0),st(1); fstp Skewed; fld Skewed; fistp I
    fld st(2); fadd st(0),st(1); fstp Skewed; fld Skewed; fistp J
    fadd st(0),st(3); fstp Skewed; fld Skewed; fistp K
    fldcw TargetCW
    // Unskew each axis as (coordinate - index) + (I+J+K)/6.
    fild I; fiadd J; fiadd K; fmul qword ptr [r10+8]
    fxch st(1); fisub I; fadd st(0),st(1)
    fxch st(2); fisub J; fadd st(0),st(1)
    fxch st(3); fisub K; faddp
    // Stack now Z, X, Y. FUCOM sets C0 on less-than or unordered.
    fucom st(2); fnstsw ax; test ah,5; setnz ZLessY
    fxch st(1); fucom st(1); fnstsw ax; test ah,5; setnz XLessZ
    fxch st(2); fucom st(2); fnstsw ax; test ah,5; setnz YLessX
    lea r9,Origin
    fstp tbyte ptr [r9+TSimplexPoint.Y]
    fstp tbyte ptr [r9+TSimplexPoint.Z]
    fstp tbyte ptr [r9+TSimplexPoint.X]
  end ['rax','rcx','rdx','r8','r9','r10'];

  // Keep the cyclic comparisons even on ties. For equal X,Y,Z the
  // interior corners use steps (0,0,0) and (1,1,1), respectively.
  SimplexCorner(Origin, Sum, P, I, J, K, 0, 0, 0, 0);
  SimplexCorner(Origin, Sum, P, I, J, K, 1, YLessX * (1 - XLessZ),
    ZLessY * (1 - YLessX), XLessZ * (1 - ZLessY));
  SimplexCorner(Origin, Sum, P, I, J, K, 2, 1 - XLessZ * (1 - YLessX),
    1 - YLessX * (1 - ZLessY), 1 - ZLessY * (1 - XLessZ));
  SimplexCorner(Origin, Sum, P, I, J, K, 3, 1, 1, 1);

  asm
    mov rcx,x; mov rdx,y; mov r8,z; lea r9,Sum; mov r10,P
    fld qword ptr [r9]; fmul qword ptr [r10-16]
    fadd qword ptr [rcx]; fstp qword ptr [rcx]
    fld qword ptr [r9+8]; fmul qword ptr [r10-16]
    fadd qword ptr [rdx]; fstp qword ptr [rdx]
    fld qword ptr [r9+16]; fmul qword ptr [r10-16]
    fadd qword ptr [r8]; fstp qword ptr [r8]
    fnclex; fldcw SavedCW
  end ['rcx','rdx','r8','r9','r10'];
end;
{$pop}
