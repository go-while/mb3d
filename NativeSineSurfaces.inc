// The two surfaces share the same exponential level set. The stored
// exponentials are Doubles, but the product is formed before rounding
// their exponents to the Double range.
{$push}
{$asmmode intel}
procedure SineSurface(var x, y, z: Double; It: TPIteration3D; Tower: Boolean);
var
  P: Pointer;
  Pt: TStockShape;
  SavedCW, TargetCW: Word;
  BendX, BendY: Boolean;
  A, B, C, S, H, K, X0, Y0, XY, Sum, Den, D, Z0: Double;
begin
  P := It^.PVar;
  Pt := StockShapePoint(x, y, z, It, 32, 64, 68);
  RotateStock(Pt.X, Pt.Y, Pt.Z, P, 88);
  X0 := Pt.X;
  Y0 := Pt.Y;
  Z0 := Pt.Z;
  A := OptionD(P, 144);
  B := OptionD(P, 152);
  H := OptionD(P, 128);
  asm mov TargetCW,$027F; fnstcw SavedCW; fldcw TargetCW end;
  BendX := False;
  BendY := False;
  if Tower then
  begin
    // FPATAN uses the angle from the Y axis in the stock formula.
    asm
      fld X0; fld Y0; fpatan; fmul B; fld st(0); fsin; fxch st(1); fcos
      fstp C; fstp S
      fld X0; fmul st(0), st(0)
      fld Y0; fmul st(0), st(0); faddp; fsqrt
      fld st(0); fmul C; fstp Y0
      fmul S; fstp X0
    end;
    B := A;
  end
  else
  begin
    if A <= 0.5 then A := (0.5 - A) + 0.5
    else BendX := True;
    if B <= 0.5 then B := (0.5 - B) + 0.5
    else BendY := True;
  end;
  asm
    fld X0; cmp BendX,0; je @ScaleX; fsin
  @ScaleX:
    fmul A; fldl2e; fmulp
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fstp st(1); fst X0
    fld Y0; cmp BendY,0; je @ScaleY; fsin
  @ScaleY:
    fmul B; fldl2e; fmulp
    fld1; fld st(1); fprem; f2xm1; faddp; fscale; fstp st(1); fst Y0
    fmulp; fstp XY
    fld X0; fmul st(0), st(0)
    fld Y0; fmul st(0), st(0); faddp; fstp Sum
    fld XY; fmul st(0), st(0); fld1; faddp; fstp Den
    fld Z0; fsin; fmul H; fmul XY
    fldz; fucomip st(0), st(1)
    jae @Negative
    fadd Sum; fdiv Den
    jmp @Logarithm
  @Negative:
    fchs; fadd Den; fdivr Sum
  @Logarithm:
    // The original uses log2(e) * log2(ratio) for both surfaces.
    fldl2e; fxch st(1); fyl2x
    // Keep FYL2X's extra bits until the original division by scale.
    cmp Tower,0; je @NormalizeScherk
    fdiv A; fabs; jmp @StoreDistance
  @NormalizeScherk:
    fabs
    fld A; fmul st(0),st(0)
    fld B; fmul st(0),st(0); faddp; fsqrt; fdivp st(1),st(0)
  @StoreDistance:
    fstp D; fnclex; fldcw SavedCW
  end;
  K := PDouble(P)^;
  D := (D - OptionD(P, 136)) * K;
  if not Pt.Apply then D := D / Pt.Scale;
  It^.Rout := D;
  It^.Dfree1 := Abs(OptionD(P, 16) + It^.ItResultI * OptionD(P, 76));
end;
{$pop}

procedure NativeKTowerIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  SineSurface(x, y, z, It, True);
end;

procedure NativeScherkIFS(var x, y, z, w: Double; It: TPIteration3D);
begin
  SineSurface(x, y, z, It, False);
end;
