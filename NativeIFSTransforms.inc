// Win64's ArcTan2 treats a negative zero ordinate as positive on the
// negative X axis. FPATAN uses its sign when choosing the folding sector.
function StockAngle(Y, X: Double): Double; inline;
begin
  if (Y = 0) and not IsNaN(X) then
  begin
    if PInt64(@X)^ < 0 then Result := Pi else Result := 0;
    if PInt64(@Y)^ < 0 then Result := -Result;
  end
  else Result := ArcTan2(Y, X);
end;

procedure AddRotateIFS(var x, y, z: Double; P: Pointer); inline;
begin
  x := x + OptionD(P, 16);
  y := y + OptionD(P, 24);
  z := z + OptionD(P, 32);
  RotateStock(x, y, z, P, 36);
end;

procedure ScaleIFS(var x, y, z: Double; It: TPIteration3D; Scale: Double); inline;
begin
  x := x * Scale;
  y := y * Scale;
  z := z * Scale;
  It^.VaryScale := It^.VaryScale * Scale;
end;

function NearestIFS(V: Double): Double; inline;
begin
  // FRNDINT keeps signed zero and has no integer range limit.
  Result := V;
  if Abs(V) < 4503599627370496.0 then
  begin
    Result := Round(V);
    if Result = 0 then Result := V * 0.0;
  end;
end;

{$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_DIFS)}
type
  TSectorTrig = record
    Angle, SN, CS: Double;
    CW: Word;
  end;

threadvar
  SectorTrig: array[-8..8] of TSectorTrig;

{$push}
{$asmmode intel}
procedure SectorSinCos(Sector, Radians: Double; out SN, CS: Double); inline;
var
  Entry: ^TSectorTrig;
  CW: Word;
begin
  // Sector only selects a slot. Compare the actual rounded input to
  // FSINCOS, including the effects of the order, turn constant and MXCSR.
  // Leave zero, nonfinite and extreme angles to the original routine.
  if (Abs(Sector) <= High(SectorTrig)) and
     (Abs(Radians) >= 1E-12) and (Abs(Radians) <= 64) then
  begin
    asm fnstcw CW end;
    // A hit must not suppress a trap or reuse a different rounding mode.
    if (CW and $3F) = $3F then
    begin
      Entry := @SectorTrig[Trunc(Sector)];
      if (Entry^.CW = CW) and (Entry^.Angle = Radians) then
      begin
        SN := Entry^.SN;
        CS := Entry^.CS;
        Exit;
      end;
      SinCosD(Radians, SN, CS);
      Entry^.Angle := Radians;
      Entry^.CW := CW;
      Entry^.SN := SN;
      Entry^.CS := CS;
      Exit;
    end;
  end;
  SinCosD(Radians, SN, CS);
end;
{$pop}
{$endif}

procedure FoldSectorIFS(var x, y: Double; Angle: Double; P: Pointer;
  OrderAt: PtrUInt; Symmetric: Boolean);
var
  Order, Sector, SN, CS, NewY: Double;
begin
  Order := OptionI(P, OrderAt);
  Sector := NearestIFS(Angle * PDouble(P)[0] * Order);
  // All stock callers use a positive turn constant. For positive orders
  // the central sector keeps its signed zero through division and sine.
  // Keep the products below even at zero for signed axes and infinities.
  if (Sector = 0) and (Order > 0) then
  begin
    SN := Sector;
    CS := 1;
  end
  {$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_DIFS)}
  else if Order > 0 then SectorSinCos(Sector, Sector / Order * PDouble(P)[1], SN, CS)
  {$endif}
  else SinCosD(Sector / Order * PDouble(P)[1], SN, CS);
  NewY := y * CS + x * SN;
  // The parity check uses a 32-bit FIST, which returns an even value on overflow.
  if Symmetric and not ((Sector >= Low(Integer)) and (Sector <= High(Integer)) and
          Odd(Trunc(Sector))) then NewY := -NewY;
  x := x * CS - y * SN;
  y := NewY;
end;

procedure SymmetricFoldIFS(var x, y: Double; Angle: Double; P: Pointer); inline;
begin
  FoldSectorIFS(x, y, Angle, P, 72, True);
end;

procedure NativePolyFoldsymIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  AddRotateIFS(x, y, z, It^.PVar);
  SymmetricFoldIFS(x, y, OptionD(It^.PVar, 80) - StockAngle(y, x), It^.PVar);
end;

procedure NativeApollo2DIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  XYScale, MulZ, R2, Inv, Imag: Double;
begin
  P := It^.PVar;
  XYScale := OptionD(P, 80);
  MulZ := OptionD(P, 32);
  x := x * XYScale + OptionD(P, 16);
  y := y * XYScale;
  SymmetricFoldIFS(x, y, -StockAngle(y, x), P);
  x := x + OptionD(P, 24);
  RotateStock(x, y, z, P, 36);
  z := z * MulZ;
  Imag := -y;
  R2 := Sqr(Imag) + Sqr(x);
  Inv := 1 / (XYScale * (R2 + 1 + (x + x)));
  x := (R2 - 1) * Inv + OptionD(P, 88);
  y := -(Imag + Imag) * Inv;
  It^.VaryScale := It^.VaryScale * Abs(MulZ);
end;

{$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_ROTATE)}
procedure PortableTransformIFS(var x, y, z, w: Double; It: TPIteration3D);
{$else}
procedure NativeTransformIFS(var x, y, z, w: Double; It: TPIteration3D);
{$endif}
var
  P: Pointer;
begin
  P := It^.PVar;
  ScaleIFS(x, y, z, It, OptionD(P, 88));
  AddRotateIFS(x, y, z, P);
  if OptionI(P, 72) <> 0 then x := Abs(x);
  if OptionI(P, 76) <> 0 then y := Abs(y);
  if OptionI(P, 80) <> 0 then z := Abs(z);
end;

{$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_ROTATE)}
{$push}
{$asmmode intel}
procedure NativeTransformIFS(var x, y, z, w: Double; It: TPIteration3D); assembler; nostackframe;
asm
  // Win64 leaf. Only pack the renderer's XYZ before C1. W is unused.
  mov rax,[rsp+40]
  lea r11,[rax-32]
  cmp rcx,r11
  jne @Portable
  lea r11,[rax-24]
  cmp rdx,r11
  jne @Portable
  lea r11,[rax-16]
  cmp r8,r11
  jne @Portable
  mov r10,[rax+TIteration3D.PVar]
  // Preserve sequential stores if [P-88,P-8) intersects X through VaryScale.
  lea r11,[r10-8]
  cmp r11,rcx
  jbe @Fast
  lea r11,[rax+TIteration3D.VaryScale+8+88]
  cmp r10,r11
  jae @Fast
@Portable:
  jmp PortableTransformIFS
@Fast:
  movsd xmm2,qword ptr [r10-88]
  unpcklpd xmm2,xmm2
  movupd xmm0,[rcx]
  movsd xmm1,qword ptr [r8]
  movhpd xmm1,qword ptr [rax+TIteration3D.VaryScale]
  mulpd xmm0,xmm2
  mulpd xmm1,xmm2
  movsd xmm3,qword ptr [r10-16]
  movhpd xmm3,qword ptr [r10-24]
  movhpd qword ptr [rax+TIteration3D.VaryScale],xmm1
  addpd xmm0,xmm3
  addsd xmm1,qword ptr [r10-32]

  // Row C starts with X*Cx + Y*Cy. Coefficients run backwards in P.
  movsd xmm2,qword ptr [r10-64]
  pshufd xmm2,xmm2,1
  cvtps2pd xmm2,xmm2
  movapd xmm4,xmm0
  mulpd xmm4,xmm2
  movhlps xmm3,xmm4
  addsd xmm4,xmm3

  // Rows A/B use lanes 3 and 0 of each four-Single window.
  movups xmm2,[r10-48]
  pshufd xmm2,xmm2,3
  cvtps2pd xmm2,xmm2
  movapd xmm5,xmm0
  unpcklpd xmm5,xmm5
  mulpd xmm5,xmm2
  movups xmm2,[r10-52]
  pshufd xmm2,xmm2,3
  cvtps2pd xmm2,xmm2
  unpckhpd xmm0,xmm0
  mulpd xmm0,xmm2
  addpd xmm5,xmm0
  movups xmm2,[r10-56]
  pshufd xmm2,xmm2,3
  cvtps2pd xmm2,xmm2
  movapd xmm0,xmm1
  unpcklpd xmm0,xmm0
  mulpd xmm0,xmm2
  addpd xmm5,xmm0
  cvtss2sd xmm3,dword ptr [r10-68]
  mulsd xmm1,xmm3
  addsd xmm4,xmm1

  // Flags Z,Y,X in dwords 0,1,2. Keep the sign only for zero flags.
  movups xmm2,[r10-80]
  pxor xmm0,xmm0
  pcmpeqd xmm2,xmm0
  pshufd xmm3,xmm2,$48
  pshufd xmm2,xmm2,0
  pcmpeqd xmm0,xmm0
  psrlq xmm0,1
  por xmm3,xmm0
  por xmm2,xmm0
  andpd xmm5,xmm3
  andpd xmm4,xmm2
  movupd [rcx],xmm5
  movsd qword ptr [r8],xmm4
end;
{$pop}
{$endif}

procedure NativeFernTransform(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;

  procedure RotateFern(var Axis: Double; Offset: PtrUInt);
  var
    SN, CS, NewAxis: Double;
  begin
    SN := OptionS(P, Offset);
    CS := OptionS(P, Offset + 4);
    NewAxis := Axis * CS - x * SN;
    x := x * CS + Axis * SN;
    Axis := NewAxis;
  end;

begin
  P := It^.PVar;
  if -(Abs(y) * OptionS(P, 68) + x) >= OptionS(P, 12) then
  begin
    x := x + OptionS(P, 12);
    ScaleIFS(x, y, z, It, OptionS(P, 16));
    RotateFern(y, 20);
    RotateFern(z, 28);
  end
  else if y >= 0 then
  begin
    x := x + OptionS(P, 64);
    RotateFern(y, 52);
    ScaleIFS(x, y, z, It, OptionS(P, 48));
  end
  else
  begin
    y := -y;
    if y >= 0 then
    begin
      x := x + OptionS(P, 60);
      RotateFern(y, 40);
      ScaleIFS(x, y, z, It, OptionS(P, 36));
    end
    else ExchangeStockAxes(x, y);  // Unordered FTST stores the exchanged pair.
  end;
end;

procedure NativeTilingIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;

  function Tile(V, Offset, Size, Shift: Double): Double;
  var
    U, Cell: Double;
  begin
    U := (V - Offset) / Size;
    // CVTPD2DQ writes the minimum signed integer on invalid conversion.
    if (U >= Low(Integer)) and (U < High(Integer) + 0.5) then Cell := Round(U)
    else Cell := Low(Integer);
    Result := (U - Cell) * Size + Shift;
  end;

  procedure TilePair(var A, B, C: Double);
  begin
    A := Tile(A, OptionD(P, 32), OptionD(P, 48), OptionD(P, 64));
    B := Tile(B, OptionD(P, 24), OptionD(P, 40), OptionD(P, 56));
    C := C - OptionD(P, 16);
  end;

begin
  P := It^.PVar;
  if Odd(OptionI(P, 68)) then TilePair(y, z, x) else TilePair(x, y, z);
end;

procedure NativeAmazingIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Scale, Limit: Double;

  function Fold(V, Edge: Double): Double;
  begin
    Result := Abs(V + Edge) - (Abs(V - Edge) + V);
  end;

begin
  P := It^.PVar;
  // The stock code applies the first fold option to Z and the last to X.
  z := Fold(z, OptionD(P, 76));
  y := Fold(y, OptionD(P, 84));
  x := Fold(x, OptionD(P, 92));
  AddRotateIFS(x, y, z, P);
  Scale := 1 / (Sqr(x) + Sqr(y) + Sqr(z));
  if Scale <= 1 then Exit;
  Limit := OptionD(P, 100);
  if Scale > Limit then Scale := Limit;
  ScaleIFS(x, y, z, It, Scale);
  It^.VaryScale := Abs(It^.VaryScale);
end;

procedure NativeCayley2IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  MulZ, XX, YY, XY, M, Denom: Double;
begin
  AddRotateIFS(x, y, z, It^.PVar);
  MulZ := OptionD(It^.PVar, 76);
  z := z * MulZ;
  It^.VaryScale := Abs(MulZ) * It^.VaryScale;
  XX := Sqr(x);
  YY := Sqr(y);
  M := Sqr(YY) + (2 * (YY * XX) + Sqr(XX));
  XY := y * x;
  Denom := M + 4 * XY + 1;
  x := (M - 1) / Denom;
  y := 2 * (YY - XX) / Denom;
end;

procedure NativeFoldingHexIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  K: PDouble;
  Grid: Double;

  function FoldCell(V, Step: Double): Double;
  var
    N: Double;
  begin
    V := Abs(V - Step);
    N := NearestIFS(V / Step * K[0] - K[0]);
    Result := Abs(-((N + N + 1) * Step) + V);
  end;

  procedure Reflect;
  var
    D: Double;
  begin
    D := x * K[2] + y * K[3] + K[4];
    D := D - Abs(D);
    x := -(D * K[2]) + x;
    y := -(D * K[3]) + y;
  end;

begin
  K := PDouble(It^.PVar);
  Grid := OptionD(It^.PVar, 16);
  x := FoldCell(x, Grid);
  y := FoldCell(y, Grid * K[1]);
  Reflect;
  x := Abs(x);
  y := Abs(y);
  Reflect;
end;

procedure NativeTotoricalIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Radial, Radius, A1, A2, Fold: Double;

  function FoldAngle(A: Double): Double;
  var
    Period, D: Double;
  begin
    if (Fold = 0) or IsNaN(Fold) then Exit(A);
    Period := 4 * Fold;
    D := A - NearestIFS(A / Period) * Period;
    Result := -D + (Abs(D + Fold) - Abs(D - Fold));
  end;

begin
  P := It^.PVar;
  Radial := Sqrt(Sqr(z) + Sqr(y)) - OptionD(P, 16);
  Radius := Sqrt(Sqr(Radial) + Sqr(x));
  A2 := Abs(StockAngle(Radial, -x) - PDouble(P)[0]);
  A1 := Abs(StockAngle(y, z));
  if OptionI(P, 68) <> 0 then
  begin
    A1 := A1 * PDouble(P)[1];
    A2 := A2 * PDouble(P)[1];
  end;
  Fold := OptionD(P, 76);
  x := FoldAngle(A1 * OptionD(P, 24) - OptionD(P, 32));
  y := FoldAngle(A2 * OptionD(P, 40) - OptionD(P, 48));
  z := Radius * OptionD(P, 56) - OptionD(P, 64);
end;

procedure NativeTransform2IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
begin
  // Transform2 applies absolute values before rotation and translation.
  P := It^.PVar;
  if OptionI(P, 72) <> 0 then x := Abs(x);
  if OptionI(P, 76) <> 0 then y := Abs(y);
  if OptionI(P, 80) <> 0 then z := Abs(z);
  RotateStock(x, y, z, P, 36);
  x := x + OptionD(P, 16);
  y := y + OptionD(P, 24);
  z := z + OptionD(P, 32);
end;

procedure TileBrickIFS(var x, y, z: Double; P: Pointer; Inclined: Boolean);
var
  Width, Height, Row: Double;
  Index: Integer;
begin
  AddRotateIFS(x, y, z, P);
  Width := OptionD(P, 76);
  Height := OptionD(P, 84);
  // Only the row is first rounded to a 32-bit integer.
  Row := y / Height;
  if (Row >= Low(Integer) - 0.5) and (Row < High(Integer) + 0.5) then
    Index := Round(Row)
  else Index := Low(Integer);
  y := y - Index * Height;
  if Inclined then x := OptionD(P, 92) * Index + x
  else if not Odd(Index) then x := x + OptionD(P, 92);
  x := x - NearestIFS(x / Width) * Width;
end;

procedure NativeTilingbrickIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  TileBrickIFS(x, y, z, It^.PVar, False);
end;

procedure NativeTilingbrick2IFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  TileBrickIFS(x, y, z, It^.PVar, True);
end;

procedure NativeMenger1IFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Scale, Undo: Double;
begin
  P := It^.PVar;
  x := Abs(x);
  y := Abs(y);
  z := Abs(z);
  if x < y then ExchangeStockAxes(x, y);
  if x < z then ExchangeStockAxes(x, z);
  if y < z then ExchangeStockAxes(y, z);
  RotateStock(x, y, z, P, 44);
  Scale := OptionD(P, 16);
  It^.VaryScale := It^.VaryScale * Scale;
  x := x * Scale - (Scale - 1) * OptionD(P, 24);
  y := y * Scale - (Scale - 1) * OptionD(P, 32);
  Undo := (Scale - 1) / Scale * OptionD(P, 40);
  z := Scale * (Undo - Abs(z - Undo));
end;

procedure NativeFoldingoctIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C: Integer;
begin
  P := It^.PVar;
  AddRotateIFS(x, y, z, P);
  A := OptionI(P, 72);
  B := OptionI(P, 76);
  C := OptionI(P, 80);
  if Odd(A) then x := Abs(x);
  if Odd(B) then y := Abs(y);
  if Odd(C) then z := Abs(z);
  if ((A and 2) <> 0) and not (x > y) then ExchangeStockAxes(x, y);
  if ((B and 2) <> 0) and not (x > z) then ExchangeStockAxes(x, z);
  ExchangeStockAxes(x, y);
  if ((C and 2) <> 0) and not (x > z) then ExchangeStockAxes(x, z);
end;

procedure NativeTransqIFS(var x, y, z, w: Double; It: TPIteration3D);
  procedure Quadratic(var V: Double; Power: Double);
  begin
    V := 1 - Abs(V);
    if V > 0 then
    begin
      Power := Power - 1;
      V := (1 - Power) * V + Power * V * V;
    end;
  end;
begin
  AddRotateIFS(x, y, z, It^.PVar);
  Quadratic(x, OptionD(It^.PVar, 76));
  Quadratic(y, OptionD(It^.PVar, 84));
end;

procedure NativePolyFoldIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  AddRotateIFS(x, y, z, It^.PVar);
  FoldSectorIFS(x, y, OptionD(It^.PVar, 80) - StockAngle(y, x), It^.PVar, 72, False);
end;

procedure NativePolyFoldExIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  NativePolyFoldIFS(x, y, z, w, It);
  FoldSectorIFS(x, z, OptionD(It^.PVar, 92) - StockAngle(z, x), It^.PVar, 84, False);
end;

procedure NativePolyFoldExsymIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  NativePolyFoldsymIFS(x, y, z, w, It);
  FoldSectorIFS(x, z, OptionD(It^.PVar, 92) - StockAngle(z, x), It^.PVar, 84, True);
end;

procedure NativeTransLogSpIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  K: PDouble;
  Radius, LogR, Theta, Bend, Arms, Tight, A, B, Scale: Double;
  {$if defined(CPUX86_64) and defined(WIN64)}
  U, V, MulR, InvCircle: Double;
  SavedCW, TargetCW: Word;
  {$endif}
begin
  P := It^.PVar;
  K := P;
  AddRotateIFS(x, y, z, P);
  Bend := OptionI(P, 72);
  Arms := OptionI(P, 76);
  Tight := OptionD(P, 84);
  {$if defined(CPUX86_64) and defined(WIN64)}
  // The Win32 spiral stores a copy for the scale update, but takes
  // log2 before narrowing the radius. Even a finite XY pair can have
  // a squared norm outside the Double exponent range.
  U := x;
  V := y;
  MulR := OptionD(P, 92);
  InvCircle := K[0];
  {$push}
  {$asmmode intel}
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    fld U; fmul st(0),st(0)
    fld V; fmul st(0),st(0)
    faddp st(1),st(0); fsqrt; fmul MulR; fst Radius
    fld Tight; fxch st(1); fyl2x; fmul InvCircle; fstp LogR
    fld V; fld U; fpatan; fmul InvCircle; fstp Theta
    fnclex; fldcw SavedCW
  end;
  {$pop}
  {$else}
  Radius := Sqrt(Sqr(x) + Sqr(y)) * OptionD(P, 92);
  LogR := Tight * Math.Log2(Radius) * K[0];
  Theta := StockAngle(y, x) * K[0];
  {$endif}
  A := Bend * LogR + Arms * Theta;
  B := Arms * LogR - Bend * Theta;
  x := (NearestIFS(A) - A) * K[1];
  y := (NearestIFS(B) - B) * K[1];
  Scale := (Sqrt(Radius) + K[2]) / It^.VaryScale;
  It^.VaryScale := Scale * Sqrt(Sqr(Arms) + Sqr(Bend) + Sqr(Tight)) * K[3];
end;

procedure NativeApollo3DIFS(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Scale, R2, Denom, U, V, MulZ: Double;
begin
  P := It^.PVar;
  Scale := OptionD(P, 80);
  x := x * Scale + OptionD(P, 16);
  y := y * Scale;
  SymmetricFoldIFS(x, y, -StockAngle(y, x), P);
  x := x + OptionD(P, 24);
  RotateStock(x, y, z, P, 36);
  R2 := Sqr(y) + Sqr(x);
  Denom := R2 + 1 + (x + x);
  U := (R2 - 1) / Denom + OptionD(P, 88);
  V := (y + y) / Denom;
  x := U / Scale;
  y := V / Scale;
  MulZ := OptionD(P, 32) / Sqrt(Sqr(U) + Sqr(V) + OptionD(P, 96));
  It^.VaryScale := It^.VaryScale * Abs(MulZ);
  z := z * MulZ;
end;

procedure NativeFoldinginfyIFS(var x, y, z, w: Double; It: TPIteration3D);
  procedure Fold(var V: Double; Size: Double);
  var
    Period: Double;
  begin
    if (Size = 0) or IsNan(Size) then Exit;
    Period := Size * 4;
    V := V - NearestIFS(V / Period) * Period;
    V := -V + (Abs(V + Size) - Abs(V - Size));
  end;
begin
  AddRotateIFS(x, y, z, It^.PVar);
  Fold(x, OptionD(It^.PVar, 76));
  Fold(y, OptionD(It^.PVar, 84));
  Fold(z, OptionD(It^.PVar, 92));
end;
