// LoRes and LoHex share the same scale, options and distance functions.
// The worker uses 53-bit arithmetic with the x87 exponent range. Round
// back to Double at the original stores between stages.
{$push}
{$asmmode intel}

function CellDot(var Pt: TStockShape; A, B, C: Single): Double;
var
  V: Double;
begin
  asm
    mov rdx,Pt
    fld qword ptr [rdx+TStockShape.X]; fmul A
    fld qword ptr [rdx+TStockShape.Y]; fmul B; faddp
    fld qword ptr [rdx+TStockShape.Z]; fmul C; faddp
    fstp V
  end ['rdx'];
  Result := V;
end;

procedure RotateCell(var Pt: TStockShape; P: Pointer; Post: Boolean);
var
  M: PSingle;
  A, B, C: Double;
begin
  // The PostRot matrix is used before the fold. PixelRot is transposed
  // on the way out. A partial dot product can exceed the Double range.
  if Post then
  begin
    M := PSingle(PByte(P) - 96);
    A := CellDot(Pt, M[0], M[-3], M[-6]);
    B := CellDot(Pt, M[-1], M[-4], M[-7]);
    C := CellDot(Pt, M[-2], M[-5], M[-8]);
  end
  else
  begin
    M := PSingle(PByte(P) - 132);
    A := CellDot(Pt, M[0], M[-1], M[-2]);
    B := CellDot(Pt, M[-3], M[-4], M[-5]);
    C := CellDot(Pt, M[-6], M[-7], M[-8]);
  end;
  Pt.X := A;
  Pt.Y := B;
  Pt.Z := C;
end;

// FIST deliberately uses a signed 32-bit cell index, including its
// indefinite value on overflow. For residual r the two smoothing curves
// are 16*r^5 and (r+0.5)^8. Only LoRes supports the latter.
function CellAxis(V: Double; P: Pointer; OldSmooth: Boolean): Double;
var
  N: Integer;
  Folded: Double;
begin
  asm
    mov r10,P
    fld V; fmul qword ptr [r10-76]
    fist N; fisub N
    cmp OldSmooth,0; jne @Old
    fld st(0); fmul st(0),st(0); fmul st(0),st(0); fmulp
    fmul qword ptr [r10]
    jmp @Finish
  @Old:
    fadd qword ptr [r10+16]
    fmul st(0),st(0); fmul st(0),st(0); fmul st(0),st(0)
  @Finish:
    fiadd N; fmul qword ptr [r10-84]; fstp Folded
  end ['r10'];
  Result := Folded;
end;

// Apply the same fifth-power curve F to the skew coordinates. The two
// nested folds retain the x87 value between applications of F. U is also
// saved as a Double for the projection, but its negation stays unrounded.
procedure HexCellXZ(var Pt: TStockShape; P: Pointer);
var
  N: Integer;
  A, B, Sum, U: Double;
begin
  asm
    mov r10,P; mov rdx,Pt
    fld qword ptr [rdx+TStockShape.X]; fmul qword ptr [r10+48]
    fmul qword ptr [r10-76]; fstp A
    fld qword ptr [rdx+TStockShape.Z]; fmul qword ptr [r10-76]; fstp B

    // Sum = F(A + B)
    fld A; fadd B
    fist N; fisub N; fld st(0); fmul st(0),st(0); fmul st(0),st(0)
    fmulp; fmul qword ptr [r10]; fiadd N; fstp Sum

    // U = F((F(B - A) + Sum) * oneThird)
    fld B; fsub A
    fist N; fisub N; fld st(0); fmul st(0),st(0); fmul st(0),st(0)
    fmulp; fmul qword ptr [r10]; fiadd N
    fadd Sum; fmul qword ptr [r10+24]
    fist N; fisub N; fld st(0); fmul st(0),st(0); fmul st(0),st(0)
    fmulp; fmul qword ptr [r10]; fiadd N; fst U; fchs

    // V = F((F(2*A + 1) + Sum) * oneThird) - U
    fld A; fadd st(0),st(0); fld1; faddp
    fist N; fisub N; fld st(0); fmul st(0),st(0); fmul st(0),st(0)
    fmulp; fmul qword ptr [r10]; fiadd N
    fadd Sum; fmul qword ptr [r10+24]
    fist N; fisub N; fld st(0); fmul st(0),st(0); fmul st(0),st(0)
    fmulp; fmul qword ptr [r10]; fiadd N; faddp

    // X = 1.5*U / resolution, Z = (V + 0.5*U)*sqrt(3) / resolution.
    // Use the packed reciprocal, including its clamp.
    fld U; fmul qword ptr [r10+32]; fmul qword ptr [r10-84]
    fstp qword ptr [rdx+TStockShape.X]
    fld U; fmul qword ptr [r10+16]; faddp
    fmul qword ptr [r10+40]; fmul qword ptr [r10-84]
    fstp qword ptr [rdx+TStockShape.Z]
  end ['rdx','r10'];
end;

const
  CellSphere = 0;
  CellTorus = 1;
  CellCone = 2;
  CellTorusBound = 3;

// Test the unscaled distance against one before the optional division.
// A sphere and a bounding sphere add the three squares in different orders.
function CellDistance(var Pt: TStockShape; P: Pointer; Kind: Integer;
  out WithinOne: Boolean): Double;
var
  D: Double;
  Inside: Boolean;
begin
  asm
    mov r10,P; mov rdx,Pt
    fld qword ptr [rdx+TStockShape.X]; fmul st(0),st(0)
    fld qword ptr [rdx+TStockShape.Y]; fmul st(0),st(0)
    cmp Kind,CellSphere; jne @Radial
    fld qword ptr [rdx+TStockShape.Z]; fmul st(0),st(0)
    faddp; faddp; fsqrt
    jmp @Radius
  @Radial:
    faddp
    cmp Kind,CellTorusBound; jne @Ring
    fld qword ptr [rdx+TStockShape.Z]; fmul st(0),st(0)
    faddp; fsqrt; fsub qword ptr [r10-92]
    jmp @Radius
  @Ring:
    fsqrt
    cmp Kind,CellCone; je @Cone
    fsub qword ptr [r10-92]; fmul st(0),st(0)
    fld qword ptr [rdx+TStockShape.Z]; fmul st(0),st(0)
    faddp; fsqrt
  @Radius:
    fsub qword ptr [r10-16]
    jmp @Distance
  @Cone:
    // Keep the side distance on ties and unordered comparisons.
    fld1; fsubp; fmul dword ptr [r10-92]
    fld qword ptr [rdx+TStockShape.Z]; fmul dword ptr [r10-88]; faddp
    fld qword ptr [rdx+TStockShape.Z]; fadd qword ptr [r10-16]
    fabs; fsub qword ptr [r10-16]
    fcom st(1); fnstsw ax; test ah,$41; jnz @Side
    fstp st(1); jmp @Distance
  @Side:
    fstp st(0)
  @Distance:
    fld1; fcomp st(1); fnstsw ax; test ah,$41; setz Inside
    test dword ptr [r10-68],1; jnz @Store
    fdiv qword ptr [r10-32]
  @Store:
    fstp D
  end ['rax','rdx','r10'];
  WithinOne := Inside;
  Result := D;
end;

procedure MeasureCellShape(var x, y, z: Double; It: TPIteration3D;
  Hex: Boolean; Kind: Integer);
var
  P: Pointer;
  Pt: TStockShape;
  OldSmooth, Fold: Boolean;
  Bound: Integer;
  D: Double;
  SavedCW, TargetCW: Word;
begin
  P := It^.PVar;
  Pt.Scale := OptionD(P, 32);
  Pt.X := x * Pt.Scale + OptionD(P, 64);
  Pt.Y := y * Pt.Scale + OptionD(P, 56);
  Pt.Z := z * Pt.Scale + OptionD(P, 48);
  // The high bits of the option never advance the orbit.
  Pt.Apply := Odd(OptionI(P, 68));
  if Pt.Apply then
  begin
    x := Pt.X;
    y := Pt.Y;
    z := Pt.Z;
    It^.VaryScale := It^.VaryScale * Pt.Scale;
  end;
  asm
    mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW
  end;
  if Kind <> CellSphere then RotateCell(Pt, P, False);
  Fold := True;
  if Kind <> CellCone then
  begin
    // LoResTIFS uses a bounding sphere. LoHexTIFS measures the torus.
    Bound := Kind;
    if (Kind = CellTorus) and not Hex then Bound := CellTorusBound;
    D := CellDistance(Pt, P, Bound, Fold);
  end;
  if Fold then
  begin
    OldSmooth := not Hex and ((OptionI(P, 68) and 2) <> 0);
    Pt.Y := CellAxis(Pt.Y, P, OldSmooth);
    if Hex then HexCellXZ(Pt, P)
    else
    begin
      Pt.X := CellAxis(Pt.X, P, OldSmooth);
      Pt.Z := CellAxis(Pt.Z, P, OldSmooth);
    end;
    if Kind <> CellSphere then RotateCell(Pt, P, True);
    D := CellDistance(Pt, P, Kind, Fold);
  end;
  asm
    fnclex; fldcw SavedCW
  end;
  It^.Rout := D;
  if Kind <> CellSphere then It^.Dfree1 := OptionD(P, 172);
end;
{$pop}

procedure NativeLoResIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureCellShape(x, y, z, It, False, CellSphere);
end;

procedure NativeLoResCIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureCellShape(x, y, z, It, False, CellCone);
end;

procedure NativeLoResTIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureCellShape(x, y, z, It, False, CellTorus);
end;

procedure NativeLoHexIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureCellShape(x, y, z, It, True, CellSphere);
end;

procedure NativeLoHexCIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureCellShape(x, y, z, It, True, CellCone);
end;

procedure NativeLoHexTIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  MeasureCellShape(x, y, z, It, True, CellTorus);
end;
