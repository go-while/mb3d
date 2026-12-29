procedure NativeAddC(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := x + Extended(It^.J1) * OptionD(It^.PVar, 16);
  y := y + Extended(It^.J2) * OptionD(It^.PVar, 24);
  z := z + Extended(It^.J3) * OptionD(It^.PVar, 32);
end;

// The stock _AmazingBox and the optional _AmazingRandom have identical
// original bytes. Keep the wide intermediate exponent until the final
// scale so even a fold near MaxDouble can return a finite result.
{$push}
{$asmmode intel}
procedure NativeAmazingBox(var x, y, z, w: Double; It: TPIteration3D);
var
  TargetCW, SavedCW: Word;
begin
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
    mov rcx,x; mov rdx,y; mov r8,z; mov r9,w
    mov r10,It; mov r10,[r10+TIteration3D.PVar]
    fld1
    fld qword ptr [rcx]; fld st(0); fsub st(0),st(2); fabs; fadd st(0),st(1)
    fxch st(1); fadd st(0),st(2); fabs; fsubrp
    fld qword ptr [rdx]; fld st(0); fsub st(0),st(3); fabs; fadd st(0),st(1)
    fxch st(1); fadd st(0),st(3); fabs; fsubrp
    fld qword ptr [r8]; fld st(0); fsub st(0),st(4); fabs; fadd st(0),st(1)
    fxch st(1); fadd st(0),st(4); fabs; fsubrp

    // The minimum-radius branch also covers unordered comparisons.
    fld st(0); fmul st(0),st(1)
    fld st(2); fmul st(0),st(3); faddp
    fld st(3); fmul st(0),st(4); faddp
    fcom qword ptr [r10-32]; fnstsw ax; test ah,1; jz @AboveMinimum
    fstp st(0); fld qword ptr [r10-24]; jmp @Scale
  @AboveMinimum:
    fld1; fcom st(1); fnstsw ax; test ah,1; jnz @Outside
    fstp st(0); fdivr qword ptr [r10-16]; jmp @Scale
  @Outside:
    fstp st(0); fstp st(0); fld qword ptr [r10-16]
  @Scale:
    fld qword ptr [r9]; fmul st(0),st(1); fstp qword ptr [r9]
    fmul st(3),st(0); fmul st(2),st(0); fmulp
    fstp qword ptr [r8]; fstp qword ptr [rdx]; fstp qword ptr [rcx]
    fstp st(0)
    fnclex; fldcw SavedCW
  end ['rax','rcx','rdx','r8','r9','r10'];
end;
{$pop}

procedure NativeFoldingTetra3d(var x, y, z, w: Double; It: TPIteration3D);

  procedure Reflect(var A, B: Double);
  begin
    if Extended(A) + B <= 0 then
    begin
      ExchangeStockAxes(A, B);
      A := -A;
      B := -B;
    end;
  end;

begin
  if OptionI(It^.PVar, 12) <> 0 then
  begin
    Reflect(x, y);
    Reflect(x, z);
    Reflect(z, y);
    if OptionI(It^.PVar, 16) = 0 then Exit;
  end;
  // Disabling the first half always enters the second.
  if Extended(x) - y <= 0 then ExchangeStockAxes(x, y);
  if Extended(x) - z <= 0 then ExchangeStockAxes(x, z);
  if Extended(y) - z <= 0 then ExchangeStockAxes(y, z);
end;

// RotatedFolding keeps all three components on the x87 stack through both
// rotations. Helispiral rounds each rotation to the stored coordinates.
procedure OperatorRotation(var A, B, C: Extended; P: Pointer; Transpose: Boolean);
var
  U, V, W: Extended;
begin
  if Transpose then
  begin
    U := A * OptionS(P, 12) + B * OptionS(P, 24) + C * OptionS(P, 36);
    V := A * OptionS(P, 16) + B * OptionS(P, 28) + C * OptionS(P, 40);
    W := A * OptionS(P, 20) + B * OptionS(P, 32) + C * OptionS(P, 44);
  end
  else
  begin
    U := A * OptionS(P, 12) + B * OptionS(P, 16) + C * OptionS(P, 20);
    V := A * OptionS(P, 24) + B * OptionS(P, 28) + C * OptionS(P, 32);
    W := A * OptionS(P, 36) + B * OptionS(P, 40) + C * OptionS(P, 44);
  end;
  A := U;
  B := V;
  C := W;
end;

procedure NativeRotatedFolding(var x, y, z, w: Double; It: TPIteration3D);
var
  A, B, C, Fold: Extended;
begin
  A := x;
  B := y;
  C := z;
  OperatorRotation(A, B, C, It^.PVar, False);
  Fold := OptionD(It^.PVar, 52);
  A := -(A - (Abs(A + Fold) - Abs(A - Fold)));
  OperatorRotation(A, B, C, It^.PVar, True);
  x := A;
  y := B;
  z := C;
end;

procedure NativeHelispiral(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Radius, Height, Angle, SN, CS: Extended;
begin
  P := It^.PVar;
  A := x;
  B := y;
  C := z;
  OperatorRotation(A, B, C, P, False);
  x := A;
  y := B;
  z := C;
  if OptionI(P, 68) = 1 then
    Radius := Sqrt(Sqr(Extended(It^.J1)) + Sqr(Extended(It^.J2)))
  else
    Radius := Sqrt(Sqr(Extended(x)) + Sqr(Extended(y)));
  if OptionI(P, 64) = 1 then Height := It^.J3 else Height := z;
  Angle := Radius * OptionD(P, 60) + Height * OptionD(P, 52)
    + Extended(OptionD(P, 76)) * PDouble(P)^;
  SinCosD(Angle, SN, CS);
  A := x;
  x := CS * A + SN * y;
  y := CS * y - SN * A;
  A := x;
  B := y;
  C := z;
  OperatorRotation(A, B, C, P, True);
  x := A;
  y := B;
  z := C;
end;

procedure NativeInvCylindrical(var x, y, z, w: Double; It: TPIteration3D);
var
  SN, CS: Extended;
begin
  SinCosD(Extended(y), SN, CS);
  y := SN * x;
  x := CS * x;
end;

type
  TPolygonOperator = (poFold, poSymmetric, poNgon);

procedure ApplyPolygonOperator(var x, y: Double; P: Pointer; Kind: TPolygonOperator);
var
  K: PDouble;
  ShiftX, ShiftY, SavedIndex: Double;
  Shift, Order, Index, Sector, A, B, SN, CS: Extended;
  Side: Integer;
begin
  K := PDouble(P);
  Order := OptionD(P, 16);
  Shift := OptionD(P, 24);
  ShiftX := OptionD(P, 32);
  ShiftY := OptionD(P, 40);
  A := Extended(x) + ShiftX;
  B := Extended(y) + ShiftY;
  Index := (StockAngle(B, A) + (OptionD(P, 48) + Shift) * K[1]) / K[0] * Order;
  Side := 0;
  if Kind = poFold then
  begin
    // FRNDINT retains signed zero and permits sectors outside the Integer range.
    Sector := Index;
    if Abs(Index) < 9223372036854775808.0 then
    begin
      Sector := Round(Index);
      if Sector = 0 then Sector := Index * 0.0;
    end;
  end
  else
  begin
    // The symmetric and ngon variants rotate the shifted point and use FISTP.
    x := A;
    y := B;
    if (Index >= Low(Integer)) and (Index < High(Integer) + 0.5) then
      Side := Round(Index)
    else Side := Low(Integer);
    Sector := Side;
  end;
  {$if defined(CPUX86_64) and defined(WIN64) and not defined(MB3D_PORTABLE_DIFS)}
  SectorSinCos(Sector, -Sector / Order * K[0] + Shift * K[1], SN, CS);
  {$else}
  SinCosD(-Sector / Order * K[0] + Shift * K[1], SN, CS);
  {$endif}
  // FSUBRP in all three formulas reverses the usual X component.
  A := y * SN - x * CS;
  if Kind = poNgon then
  begin
    SavedIndex := Index;
    B := SavedIndex;
    if OptionI(P, 52) = 0 then
    begin
      B := B - Sector;
      if not Odd(Side) then B := -B;
    end;
    B := B / Order * K[0];
  end
  else
  begin
    B := x * SN + y * CS;
    if (Kind = poSymmetric) and not Odd(Side) then B := -B;
  end;
  if Kind <> poFold then
  begin
    A := A - ShiftX;
    B := B - ShiftY;
  end;
  x := A;
  y := B;
end;

procedure NativeNgon(var x, y, z, w: Double; It: TPIteration3D);
begin
  ApplyPolygonOperator(x, y, It^.PVar, poNgon);
end;

procedure NativePolyFoldsym(var x, y, z, w: Double; It: TPIteration3D);
begin
  ApplyPolygonOperator(x, y, It^.PVar, poSymmetric);
end;

procedure NativePolyFolding(var x, y, z, w: Double; It: TPIteration3D);
begin
  ApplyPolygonOperator(x, y, It^.PVar, poFold);
end;

procedure NativeRecFold(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, Q, Edge: Extended;
  I, Count: Integer;
begin
  P := It^.PVar;
  A := Abs(x);
  B := Abs(z);
  x := B - A - OptionD(P, 24);
  z := B + A - OptionD(P, 32);
  A := -Abs(x);
  B := z;
  Q := OptionD(P, 40);
  x := (-(B + A) - Q) * PDouble(P)^;
  z := (A - B - Q) * PDouble(P)^;
  Count := OptionI(P, 44);
  if (x >= 0) and (Count > 1) and (Count <= 1000) then
  begin
    A := x;
    Edge := OptionD(P, 16);
    for I := 2 to Count do A := Abs(Edge - Abs(Edge - A));
    x := A;
  end;
end;

function OperatorReciprocal(V: Double; P: Pointer; TwoLimits: Boolean): Double;
var
  A, B: Extended;
begin
  if TwoLimits then
  begin
    A := Abs(Extended(V) * OptionD(P, 48)) + OptionD(P, 16);
    B := Abs(Sqr(Extended(V)) * OptionD(P, 56)) + OptionD(P, 32);
    Result := (-(1 / A) + OptionD(P, 24)) + (-(1 / B) + OptionD(P, 40));
  end
  else Result := 1 / (Abs(Extended(V)) + OptionD(P, 16));
  // The input sign is XORed into the stored result, including for -0.
  if PInt64(@V)^ < 0 then Result := -Result;
end;

procedure NativeReciprocalX2(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := OperatorReciprocal(x, It^.PVar, False);
end;

procedure NativeReciprocalX3b(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := OperatorReciprocal(x, It^.PVar, True);
end;

procedure NativeReciprocalY3b(var x, y, z, w: Double; It: TPIteration3D);
begin
  y := OperatorReciprocal(y, It^.PVar, True);
end;

procedure NativeScaleC4d(var x, y, z, w: Double; It: TPIteration3D);
var
  Scale, ScaleC: Double;
begin
  Scale := OptionD(It^.PVar, 16);
  ScaleC := OptionD(It^.PVar, 24);
  x := x * Scale;
  y := y * Scale;
  z := z * Scale;
  w := w * Scale;
  It^.J1 := It^.J1 * ScaleC;
  It^.J2 := It^.J2 * ScaleC;
  It^.J3 := It^.J3 * ScaleC;
  ExtIteration(It)^.J4 := ExtIteration(It)^.J4 * ScaleC;
end;

procedure NativeSinY(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  Axis: PDouble;
  A: Extended;
begin
  P := It^.PVar;
  case OptionI(P, 12) and 3 of
    0: Axis := @x;
    1: Axis := @y;
    2: Axis := @z;
  else
    Axis := @w;
  end;
  A := (Extended(Axis^) - OptionS(P, 16)) * OptionS(P, 20);
  // FSIN leaves finite inputs outside its reduction range unchanged.
  if (Abs(A) < 9223372036854775808.0) or IsInfinite(A) then A := Sin(A);
  Axis^ := A * OptionS(P, 24) + OptionS(P, 28);
end;

procedure NativeTransform(var x, y, z, w: Double; It: TPIteration3D);
var
  P: Pointer;
  A, B, C, Scale: Extended;
begin
  P := It^.PVar;
  A := Extended(x) + OptionD(P, 24);
  B := Extended(y) + OptionD(P, 32);
  C := Extended(z) + OptionD(P, 40);
  Scale := OptionD(P, 16);
  // This operator uses a Double matrix and scales both derivative slots.
  x := (A * OptionD(P, 48) + B * OptionD(P, 56) + C * OptionD(P, 64)) * Scale;
  y := (A * OptionD(P, 72) + B * OptionD(P, 80) + C * OptionD(P, 88)) * Scale;
  z := (A * OptionD(P, 96) + B * OptionD(P, 104) + C * OptionD(P, 112)) * Scale;
  w := w * Scale;
  It^.Deriv1 := It^.Deriv1 * Scale;
  if not It^.DoJulia and (OptionI(P, 116) <> 0) then
  begin
    It^.J1 := x;
    It^.J2 := y;
    It^.J3 := z;
  end;
end;

procedure NativeTranslate(var x, y, z, w: Double; It: TPIteration3D);
begin
  x := x + OptionD(It^.PVar, 16);
  y := y + OptionD(It^.PVar, 24);
  z := z + OptionD(It^.PVar, 32);
end;

procedure NativeTranslateC4d(var x, y, z, w: Double; It: TPIteration3D);
begin
  NativeTranslate(x, y, z, w, It);
  w := w + OptionD(It^.PVar, 40);
  It^.J1 := It^.J1 + OptionD(It^.PVar, 48);
  It^.J2 := It^.J2 + OptionD(It^.PVar, 56);
  It^.J3 := It^.J3 + OptionD(It^.PVar, 64);
  ExtIteration(It)^.J4 := ExtIteration(It)^.J4 + OptionD(It^.PVar, 72);
end;

procedure NativeUpdateC(var x, y, z, w: Double; It: TPIteration3D);
var
  Scale, ScaleC: Extended;
begin
  Scale := OptionD(It^.PVar, 16);
  ScaleC := OptionD(It^.PVar, 24);
  It^.J1 := x * Scale + It^.J1 * ScaleC;
  It^.J2 := y * Scale + It^.J2 * ScaleC;
  It^.J3 := z * Scale + It^.J3 * ScaleC;
end;
