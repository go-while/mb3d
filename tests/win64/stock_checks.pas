program stock_checks;

{$mode delphi}
{$apptype console}
{$ifndef CPU64}{$fatal This check exercises Win64 stock dispatch only}{$endif}

uses Interfaces, SysUtils, Classes, Math, TypeDefinitions, Math3D, DivUtils, FileHandling,
     CustomFormulas, formulas, Calc;

procedure Check(OK: Boolean; const What: String);
begin
  if OK then Exit;
  Writeln('FAIL ', What);
  Halt(1);
end;

// Compare one step with the original Win32 callback or Pascal source body.
procedure Probe(const Name: String; DE, Options, Constants, First: Integer;
  X, Y, Z, W, J1, J2, J3, Scale: Double; J4: Double = -0.4375;
  Derivative: Double = 0);
const
  Axes: array[0..2] of Double = (-1, 0.5, -0.25);
var
  I, J: Integer;
  CF: TCustomFormula;
  It: TIteration3Dext;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Apply: ThybridIteration;

  procedure Near(const Field: String; A, B: Double);
  begin
    Check(not IsNan(A) and not IsInfinite(A) and
      (Abs(A - B) <= 5e-13 * Max(1.0, Abs(B))), Name + '.' + Field);
  end;

begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, Name);
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load ' + Name);
    Apply := ThybridIteration(CF.pCodePointer);
    Check(Assigned(Apply) and not CF.bCPmemReserved and
      (CF.iDEoption = DE) and (CF.iCFOptionCount = Options) and
      (CF.iConstCount = Constants), 'metadata ' + Name);
    FillCustomVBufWithVars(@CF, Values);
    It := Default(TIteration3Dext);
    It.C1 := -11/16; It.C2 := 5/16; It.C3 := -3/4;
    It.J1 := 7/8; It.J2 := -5/32; It.J3 := 3/16; It.J4 := -7/16;
    It.Ju1 := 1/4; It.Ju2 := -3/16; It.Ju3 := 2/8; It.Ju4 := 7/8;
    It.x := 15/64; It.y := -1/8; It.z := -29/64; It.w := 9/8;
    It.PVar := CF.pConstPointer16;
    It.Rout := Sqr(It.x) + Sqr(It.y) + Sqr(It.z);
    It.Rold := 1.25; It.RStopD := 1024; It.RStop := 1024;
    It.VaryScale := -13/16; It.ItResultI := 8; It.maxIt := 18;
    It.bTmp := 2; It.Dfree1 := -3/16; It.Dfree2 := -7/8;
    It.OTrap := 1.125; It.DEoption := DE;
    It.Deriv1 := 3.75; It.Deriv2 := 1.5; It.Deriv3 := -0.875;
    Apply(It.x, It.y, It.z, It.w, @It.C1);
    Near('x', It.x, X); Near('y', It.y, Y);
    Near('z', It.z, Z); Near('w', It.w, W);
    Near('J1', It.J1, J1); Near('J2', It.J2, J2); Near('J3', It.J3, J3);
    Near('J4', It.J4, J4);
    Near('VaryScale', It.VaryScale, Scale);
    if Derivative <> 0 then Near('Deriv1', It.Deriv1, Derivative);
    Check(It.bFirstIt = First, Name + '.bFirstIt');
    if Name = 'Menger3' then
      // Both default rotations are identity. Try all six axis orders.
      for I := 0 to 2 do for J := 0 to 2 do if I <> J then
      begin
        It.x := Axes[I]; It.y := Axes[J]; It.z := Axes[3-I-J];
        It.w := 1;
        Apply(It.x, It.y, It.z, It.w, @It.C1);
        Check((It.x = 1) and (It.y = -0.5) and (It.z = 0.75) and (It.w = 3),
          'Menger3 axis order');
      end;
  finally
    FreeCF(@CF);
  end;
end;

procedure CheckTransformIFS;
const
  // Rotation by (-90, 45, -45) degrees, with sqrt(1/2) rounded to Single.
  H = 0.707106769084930419921875;
  Rows: array[0..8] of Single = (0.5, 0.5, H, -0.5, -0.5, H, H, -H, 0);
  SignBit = QWord(1) shl 63;
var
  CF: TCustomFormula;
  It: TIteration3Dext;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Apply: ThybridIteration;
  Mask, I: Integer;
  Coeff: Double;
  Expected: array[0..3] of Double;
begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, 'transformIFS');
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load transformIFS');
    Apply := ThybridIteration(CF.pCodePointer);
    Check(Assigned(Apply), 'missing transformIFS');
    Coeff := Rows[2]; // Evaluate expected products as Double.
    Values[0] := 0.5; Values[1] := 0.25; Values[2] := -0.5;
    Values[9] := -1.5;
    for Mask := 0 to 10 do
    begin
      Values[6] := -2 * (Mask and 1);
      Values[7] := Mask and 2;
      Values[8] := Mask and 4;
      if Mask >= 9 then
        for I := 0 to 2 do PQWord(@Values[I])^ := SignBit;
      FillCustomVBufWithVars(@CF, Values);
      It := Default(TIteration3Dext);
      It.PVar := CF.pConstPointer16;
      for I := 0 to 8 do PSingle(PByte(It.PVar) - 36 - 4*I)^ := Rows[I];
      It.w := 9; It.VaryScale := 1.25;
      Expected[3] := 9;
      if Mask < 8 then
      begin
        // Scaled and translated coordinates are (-2.5, -1.25, -5).
        It.x := 2; It.y := 1; It.z := 3;
        Expected[0] := -1.875 - 5*Coeff; Expected[1] := 1.875 - 5*Coeff;
        Expected[2] := -1.25*Coeff;
        for I := 0 to 2 do
          if Values[6+I] <> 0 then Expected[I] := -Expected[I];
      end
      else if Mask = 8 then
      begin
        // X and Y share a slot. Scale twice, add both offsets, store Y last.
        It.x := 2; It.y := 1; It.z := 3;
        Expected[0] := -5.25 - 5*Coeff; Expected[1] := 1; Expected[2] := 0;
      end
      else begin
        // All inputs become -0. Only the first row keeps that sign before Abs.
        Expected[0] := 0; Expected[1] := 0; Expected[2] := 0;
        if Mask = 10 then PQWord(@Expected[0])^ := SignBit;
      end;
      if Mask = 8 then Apply(It.x, It.x, It.z, It.w, @It.C1)
      else Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check(CompareMem(@It.x, @Expected, SizeOf(Expected)) and
        (It.VaryScale = -1.875), 'transformIFS case ' + IntToStr(Mask));
    end;
  finally
    FreeCF(@CF);
  end;
end;

// Exercise both RotateStock directions through one installed callback.
procedure CheckRotationOrder;
const
  Rows: array[0..8] of Single = (1, 1, 1, 0.5, 0.5, 0.25, 0, 1, 0);
  H = 18014398509481984.0; // 2^54
  V: Double = 1 - 1/1073741824;
var
  CF: TCustomFormula;
  It: TIteration3Dext;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Apply: ThybridIteration;
  I: Integer;
begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, '_updateC2');
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load rotation pair');
    FillCustomVBufWithVars(@CF, Values);
    It := Default(TIteration3Dext);
    It.PVar := CF.pConstPointer16;
    // Keep unit scale and zero offsets. Use asymmetric coefficients so
    // that a transpose or an early store into an input is observable.
    for I := 0 to 8 do PSingle(PByte(It.PVar) - 12 - 4*I)^ := Rows[I];
    It.x := H; It.y := -H; It.z := V; It.w := 9;
    It.J1 := 2; It.J2 := -1; It.J3 := 3;
    Apply := ThybridIteration(CF.pCodePointer);
    Apply(It.x, It.y, It.z, It.w, @It.C1);
    // Forward gives (V, V/4, -H). The component swaps leave (2, V/4, 3).
    Check((It.J1 = V) and (It.J2 = -1) and (It.J3 = -H), 'rotation cancellation');
    Check((It.x = 2 + V/8) and (It.y = 5 + V/8) and
      (It.z = 2 + V/16) and (It.w = 9), 'rotation transpose');
  finally
    FreeCF(@CF);
  end;
end;

// CW $027F rounds arithmetic to 53 bits but keeps the x87 exponent range.
// These ordinary hybrid steps square past the smallest Double, then rescale.
procedure CheckExponentRange;
var
  It: TIteration3Dext;
  OK1, OK2, SignedResult, FiniteLog, FiniteRoot: Boolean;
  Small: Double;

  procedure Run(const Name: String; Count: Integer; Scale: Double = 1);
  var
    CF: TCustomFormula;
    Tag: array[0..31] of Byte;
    Values: array[0..15] of Double;
    Apply: ThybridIteration;
    I: Integer;
  begin
    IniCustomF(@CF);
    try
      PutStringInCustomF(Tag, Name);
      Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load ' + Name);
      if Name = '_MobiusTpx' then Values[2] := 1;
      if Name = 'TetraFolding Pow2' then
      begin
        Values[6] := 0; Values[7] := 0; Values[8] := 0;
        Values[10] := 1;
      end;
      if Name = '_PartlyJuliaR' then
      begin
        Values[1] := 0;
        Values[10] := 2;
      end;
      if Name = '_setw' then
      begin
        Values[0] := 1; Values[1] := 1024;
        Values[4] := 1;
      end;
      if (Name = 'ASurfSmoothFold') or (Name = 'ABoxSmoothFold') then
      begin
        Values[1] := 1;
        Values[4] := 512;
      end;
      if (Name = '_sqr_3D') or (Name = '_AmazingBox') then Values[0] := Scale;
      if Pos('Tglad', Name) = 1 then
      begin
        Values[0] := 3;
        Values[1] := 5;
      end;
      if Name = 'ABoxVaryScale4d' then
      begin
        Values[2] := 0;
        Values[4] := -1;
      end;
      if Name = '_BPolygonToCircle' then Values[0] := 2;
      if Name = '_BPolyhedronToSphere' then Values[1] := 2;
      if Name = '_NeoSqrY' then Values[1] := -1;
      if (Name = '_SinhX') or (Name = '_HopSqrtX') then Values[2] := 0.125;
      FillCustomVBufWithVars(@CF, Values);
      It.PVar := CF.pConstPointer16;
      Apply := ThybridIteration(CF.pCodePointer);
      for I := 1 to Count do Apply(It.x, It.y, It.z, It.w, @It.C1);
    finally
      FreeCF(@CF);
    end;
  end;

  procedure CheckTinyPower(const Name: String; Count: Integer);
  begin
    It := Default(TIteration3Dext);
    It.x := 1/8;
    It.J1 := 1/8; It.J2 := -1/4; It.J3 := 3/8;
    Run('_sqr_3D', 8);
    Run(Name, Count);
    Check((It.x = It.J1) and (It.y = It.J2) and (It.z = It.J3),
      Name + ' radius after repeated squaring');
  end;

  procedure CheckSharpness(const Name: String);
  begin
    It := Default(TIteration3Dext);
    It.x := 4; It.w := 1;
    Run(Name, 1);
    Check((It.x = -4) and (It.y = 0) and (It.z = 0),
      Name + ' finite sharpness quotient');
  end;

  procedure CheckProjection(const Name: String);
  begin
    It := Default(TIteration3Dext);
    It.x := 15/64; It.y := -1/8; It.z := -29/64;
    It.J1 := 7/8; It.J2 := -5/32; It.J3 := 3/16;
    Run(Name, 1);
    Check((It.x = It.J1) and (It.y = It.J2) and (It.z = It.J3),
      Name + ' direction after repeated powers');
  end;

begin
  It := Default(TIteration3Dext);
  It.x := 0.25;
  Run('_sqr_3D', 8, 0.5);
  Run('_asdamTrans', 1);
  OK1 := (It.x = 0.5) and (It.y = 0) and (It.z = 0);
  It := Default(TIteration3Dext);
  It.x := 0.5; It.y := 0.5; It.z := 1;
  It.J1 := It.x; It.J2 := It.y; It.J3 := It.z;
  Run('_sqr_3D', 8);
  Run('Benesi2Pow6', 1);
  OK2 := (It.x = -0.5) and (It.y = 0.5) and (It.z = 0);
  It := Default(TIteration3Dext);
  It.y := -1;
  Run('_NeoSqrY', 1);
  Run('_reciprocalY2', 1);
  SignedResult := It.y = -2;
  It := Default(TIteration3Dext);
  It.x := 7/128;
  Run('_sqr_3D', 8);
  Small := It.x;
  Run('_SinhX', 1);
  FiniteLog := Abs(It.x + 1076 * 0.367879441) < 1e-12;
  It.x := Small;
  Run('_HopSqrtX', 1);
  // 2^-538 is normal. Comparing the exact bits also rejects zero.
  FiniteRoot := PQWord(@It.x)^ = (QWord(1023 - 538) shl 52);
  // Keep the side of the pole and the quadrant of the next iterate.
  It := Default(TIteration3Dext);
  It.x := 1;
  Run('_invbisp', 2);
  Check(Abs(It.z - Pi) < 1e-14, '_invbisp second quadrant');
  It := Default(TIteration3Dext);
  It.z := 8.6736173798840355e-19; // 2^-60
  Run('_BPolygonToCircle', 1);
  Check(It.z < -1, '_BPolygonToCircle two sides');
  It := Default(TIteration3Dext);
  It.z := 8.6736173798840355e-19;
  Run('_BPolyhedronToSphere', 1);
  Check(It.z < -1, '_BPolyhedronToSphere two sides');
  // Squaring 1/8 eight times yields 2^-768. Its square is positive
  // in the original radius calculation, even with Fold set to zero.
  It := Default(TIteration3Dext);
  It.x := 1/8;
  It.J1 := It.x;
  It.Deriv1 := 1;
  Run('_sqr_4D', 8);
  Check(PQWord(@It.x)^ = (QWord(1023 - 768) shl 52), 'small 4D input');
  Run('ABoxVaryScale4d', 1);
  Check((It.x = 1/8) and (It.Deriv1 = 2) and (It.x / Abs(It.Deriv1) = 1/16),
    '4D inverse radius after repeated squaring');
  It := Default(TIteration3Dext);
  It.Deriv1 := 1;
  Run('ABoxVaryScale4d', 1);
  Check(It.Deriv1 = 8, '4D inverse radius at the origin');
  // A tiny imaginary component still selects the off-axis branch.
  It := Default(TIteration3Dext);
  It.x := -2;
  It.y := 1e-175;
  Run('_Log4D', 1);
  Check((Abs(It.x - Ln(2.0)) < 1e-14) and (Abs(It.y - Pi) < 1e-14),
    '_Log4D negative real limit');
  It.x := 0;
  It.y := 1e-175;
  Run('_Exp4D', 1);
  Check((It.x = 1) and (Abs(It.y / 1e-175 - 1) < 1e-14),
    '_Exp4D tiny imaginary component');
  // On the third call the previous vector is (X,Y,W). Make W distinct
  // from Z and keep X at one for the preceding step.
  It := Default(TIteration3Dext);
  It.x := 1;
  It.w := 1.5;
  It.J1 := -0.5;
  Run('ManowarBulb', 3);
  Check((It.x = 0.5) and (It.y = 0) and (It.z = -0.75),
    'ManowarBulb previous point');
  // The third projection needs a direction even when the squared
  // radius is below the smallest Double.
  CheckProjection('TgladDihed');
  CheckProjection('TgladDihed2');
  CheckProjection('TgladTetra2');
  Check(SignedResult, '_NeoSqrY then _reciprocalY2');
  Check(FiniteLog, '_SinhX logarithm after repeated squaring');
  Check(FiniteRoot, '_HopSqrtX root after repeated squaring');
  Check(OK1, '_asdamTrans after repeated squaring');
  // Win32 CW $027F. A last-bit radius difference can change a later
  // escape or the normal selected after the surface search.
  It := Default(TIteration3Dext);
  It.x := 9/4;
  It.y := -7/4;
  It.z := -23/16;
  It.w := 11/8;
  It.bFirstIt := 2;
  It.VaryScale := -15/16;
  It.J1 := 7/8;
  It.J2 := -5/32;
  It.J3 := 3/16;
  Run('ABoxVaryScale2', 1);
  Check((PQWord(@It.x)^ = QWord($3FF9CA9BA7D08EEA)) and
        (PQWord(@It.y)^ = QWord($3FE295374FA11DD3)) and
        (PQWord(@It.z)^ = QWord($3FFD87DE3995418D)) and
        (PQWord(@It.w)^ = QWord($C010369606BEC481)), 'ABoxVaryScale2 powers');
  It := Default(TIteration3Dext);
  It.x := 15/64;
  It.y := -1/8;
  It.z := -29/64;
  It.w := 9/8;
  Run('Riemann2', 1);
  Check((PQWord(@It.x)^ = QWord($3FED93AA156CF8C5)) and
        (PQWord(@It.y)^ = QWord($BFC492B86802EA33)) and
        (PQWord(@It.z)^ = QWord($BFC4BCC2F32BAF6E)), 'Riemann2 shifted radius');
  // A positive 2^-768 radius must survive until the power or division.
  CheckTinyPower('MandelView', 1);
  CheckTinyPower('IQ-bulb', 1);
  CheckTinyPower('IQ-bulb old', 1);
  CheckTinyPower('General', 1);
  CheckTinyPower('ManowarBulb', 2);
  It := Default(TIteration3Dext);
  It.x := 1/8; It.z := 1;
  Run('_sqr_3D', 8);
  Run('_MobiusTpx', 1);
  Check((It.x = -1) and (It.y = 0) and (It.z = 1), '_MobiusTpx polar branch');
  It := Default(TIteration3Dext);
  It.z := 1/8; It.J3 := 1/8;
  Run('_sqr_3D', 8);
  Run('_PartlyJuliaR', 1);
  Check(It.J3 = 1/8, '_PartlyJuliaR inner seed');
  It := Default(TIteration3Dext);
  It.x := 1/8; It.z := 1; It.J1 := 1/4;
  Run('_sqr_3D', 8);
  Run('TetraFolding Pow2', 1);
  Check(It.x = -3/4, 'TetraFolding Pow2 tiny radius');
  // 2^1024 is finite until weighting in the original x87 calculation.
  It := Default(TIteration3Dext);
  It.x := 1; It.y := 2; It.z := 1;
  Run('_setw', 1);
  Check((It.w = 1) and (It.J4 = 1), '_setw zero weight');
  // A finite folded coordinate must survive scaling before storage.
  It := Default(TIteration3Dext);
  It.x := 1e308; It.w := 1;
  Run('_AmazingBox', 1, 0.5);
  Check((It.x = -5e307) and (It.w = 0.5), '_AmazingBox wide fold');
  CheckSharpness('ASurfSmoothFold');
  CheckSharpness('ABoxSmoothFold');
  Check(OK2, 'Benesi2Pow6 after repeated squaring');
end;

// The supplied source example has no Win32 FPC compiler. Compare the
// native assignment to the exponential identity for sinh instead.
// The Win32 workers run at 53-bit precision. Check the same packed input
// in that environment, at startup precision and under directed rounding.
{$push}
{$asmmode intel}
procedure CheckFoldControl(const Name: String);
const
  Modes: array[0..5] of Word = ($137F, $027F, $067F, $0E7F, $025F, $027F);
var
  CF: TCustomFormula;
  It: TIteration3Dext;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Expected: array[0..3] of Double;
  Apply: ThybridIteration;
  Saved, Requested, Restored, Before, After, Pending: Word;
  I: Integer;
begin
  IniCustomF(@CF);
  asm fnstcw Saved end;
  try
    PutStringInCustomF(Tag, Name);
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'load ' + Name);
    FillCustomVBufWithVars(@CF, Values);
    Apply := ThybridIteration(CF.pCodePointer);
    Check(Assigned(Apply), 'missing callback ' + Name);
    Pending := 0;
    for I := Low(Modes) to High(Modes) do
    begin
      It := Default(TIteration3Dext);
      It.PVar := CF.pConstPointer16;
      It.x := 0.102; It.y := -0.417; It.z := 0.251; It.w := 1.125;
      Requested := Modes[I];
      asm
        fnclex
        fldcw Requested
        fnstsw Before
      end;
      // Leave a masked invalid operation pending on the last worker call.
      if I = High(Modes) then
        asm
          fldz
          fldz
          fdivp
          fstp st(0)
          fnstsw Pending
        end;
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      asm
        fnstsw After
        fnstcw Restored
        fnclex
        fldcw Saved
      end;
      if I = High(Modes) then
        Check((Pending and 1) <> 0, Name + ' pending invalid operation');
      Check(Restored = Requested, Name + ' control word');
      Check(((Before xor After) and $3800) = 0, Name + ' x87 stack depth');
      Check((After and $5F) = 0, Name + ' exceptional result');
      if Requested <> $027F then
        Check((After and $20) = 0, Name + ' precision before restore');
      if I = 0 then Move(It.x, Expected, SizeOf(Expected))
      else Check(CompareMem(@It.x, @Expected, SizeOf(Expected)), Name + ' xyzw bits');
    end;
    if Name = 'ABoxPlatinumB' then
    begin
      // Hydra's identity fold angles and nontrivial final rotation.
      // A negative zero sine forces the original projection path.
      Values[0] := 0.9999999999999991; Values[1] := 7.216381897427737e-17;
      Values[2] := 0.996875; Values[3] := 14.75;
      Values[4] := 0.75; Values[5] := 0.75;
      FillCustomVBufWithVars(@CF, Values);
      for I := 0 to 1 do
      begin
        It := Default(TIteration3Dext);
        It.PVar := CF.pConstPointer16;
        if I = 1 then PQWord(PByte(It.PVar) - 116)^ := QWord(1) shl 63;
        It.x := 1.375; It.y := -0.417; It.z := 0.251; It.w := 1.125;
        Apply(It.x, It.y, It.z, It.w, @It.C1);
        if I = 0 then Move(It.x, Expected, SizeOf(Expected))
        else Check(CompareMem(@It.x, @Expected, SizeOf(Expected)), Name + ' Hydra xyzw bits');
      end;
    end;
  finally
    asm
      fnclex
      fldcw Saved
    end;
    FreeCF(@CF);
  end;
end;
{$pop}

procedure CheckPackedDegrees;
var
  CF: TCustomFormula;
  Data: array[0..4] of QWord;
  Input: array[0..0] of Double;
  Saved: Word;
  S, C: Double;

  procedure Pack(Mode: Word; Degrees: Double);
  begin
    Set8087CW(Mode);
    FillChar(Data, SizeOf(Data), $CD);
    Input[0] := Degrees;
    FillCustomVBufWithVars(@CF, Input);
    Check((Get8087CW = Mode) and (Data[0] = QWord($CDCDCDCDCDCDCDCD)) and
      (Data[4] = Data[0]) and (Data[3] = $3FE0000000000000), 'packed angle bounds');
    Move(Data[2], S, SizeOf(S));
    Move(Data[1], C, SizeOf(C));
  end;

begin
  IniCustomF(@CF);
  Saved := Get8087CW;
  try
    CF.iCFOptionCount := 1;
    CF.byOptionTypes[0] := 3;
    CF.pConstPointer16 := @Data[4];
    // Sin and cos as stored by the i386 option writer at each precision.
    Pack($137F, 30);
    Check((Data[2] = $3FE0000000000000) and (Data[1] = $3FEBB67AE8584CAA),
      'startup packed angle');
    Pack($027F, 90);
    Check((Data[2] = $3FF0000000000000) and (Data[1] = $3C91A60000000000),
      'worker packed angle');
    Pack($137F, MaxDouble);
    Check(Abs(Sqr(S) + Sqr(C) - 1) < 1E-12, 'unreduced packed angle');
    Pack($027F, Infinity);
    Check(IsNan(S) and IsNan(C), 'infinite packed angle');
  finally
    Set8087CW(Saved);
    FreeCF(@CF);
  end;
end;

procedure CheckSixAngles;
var
  Angles: array[0..5] of Double;
  Rotation: TSMatrix4;
  J: Integer;
begin
  // A non-axis-aligned Win32 reference. Intermediate Single rounding
  // changes both low-order elements even with these exact input angles.
  for J := 0 to 5 do Angles[J] := (7 * (37 * J + 117) - 4095) / 1024;
  BuildRotMatrix4d(Angles, Rotation);
  Check((PCardinal(@Rotation[2,0])^ = $3D59DA6A) and
        (PCardinal(@Rotation[3,0])^ = $3E3FE6CD), 'six-angle rotation');
end;

// The i386 formulas pass two registers from one callback to the next.
// Drive actual two-slot orbits so a standalone step cannot hide the loss.
procedure CheckManowarHybrids;
var
  Power, Bulb: TCustomFormula;
  It: TIteration3Dext;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Axis: Integer;

  // Put a simple point into ManowarBulb after a real producer step.
  // Its output then isolates the two saved XY values and the high ZW lane.
  procedure CheckProducer(const Name: String; X, Y, Z, W, RX, RY, RZ: Double);
  var
    Producer: TCustomFormula;
    Options: array[0..15] of Double;
    Apply: ThybridIteration;
  begin
    IniCustomF(@Producer);
    try
      PutStringInCustomF(Tag, Name);
      Check(LoadCustomFormulaFromHeader(Tag, Producer, Options), 'load ' + Name);
      if Name = 'GenIntPower' then
      begin
        Options[2] := 1;
        Options[3] := 0;
      end;
      FillCustomVBufWithVars(@Producer, Options);
      It := Default(TIteration3Dext);
      It.x := X; It.y := Y; It.z := Z; It.w := W;
      It.bFirstIt := Ord(Name <> 'KaliLinCombSSE2sm');
      It.PVar := Producer.pConstPointer16;
      Apply := ThybridIteration(Producer.pCodePointer);
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      It.x := 1; It.y := 0; It.z := 0;
      It.PVar := Bulb.pConstPointer16;
      Apply := ThybridIteration(Bulb.pCodePointer);
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((It.x = RX) and (It.y = RY) and (It.z = RZ),
        'ManowarBulb after ' + Name);
    finally
      FreeCF(@Producer);
    end;
  end;

  procedure SetUp;
  begin
    It := Default(TIteration3Dext);
    It.C1 := 1;
    It.RStop := 100;
    It.EndTo := 1;
    It.fHybrid[1] := ThybridIteration2(Bulb.pCodePointer);
    It.fHPVar[1] := Bulb.pConstPointer16;
    It.Dfree1 := 0.125;
    It.Dfree2 := -0.5;
    It.Deriv2 := 0.75;
  end;

begin
  IniCustomF(@Power);
  IniCustomF(@Bulb);
  try
    PutStringInCustomF(Tag, 'ManowarBulb');
    Check(LoadCustomFormulaFromHeader(Tag, Bulb, Values), 'load ManowarBulb');
    FillCustomVBufWithVars(@Bulb, Values);
    CheckProducer('GenIntPower', 1, 0, 0, 0, 1, 0, -0.5);
    CheckProducer('KaliLinCombSSE2sm', 1, 1, 1, 0, 1.25, -0.25, -2);
    CheckProducer('ABoxModKali', 0.5, 0.5, 1.5, 2, 1.5, 0, -1.5);
    CheckProducer('_AmazingBoxSSE2', 1, 1, 0, 0, 0.5, -1, -0.5);
    PutStringInCustomF(Tag, '_IntPowRotateC');
    Check(LoadCustomFormulaFromHeader(Tag, Power, Values), 'load _IntPowRotateC');
    Values[3] := 0;
    for Axis := 0 to 1 do
    begin
      Values[2] := Axis;
      FillCustomVBufWithVars(@Power, Values);
      SetUp;
      It.maxIt := 2;
      It.fHybrid[0] := ThybridIteration2(Power.pCodePointer);
      It.fHPVar[0] := Power.pConstPointer16;
      It.nHybrid[0] := Low(Integer) + 1;
      It.nHybrid[1] := 1;
      doHybridPas(@It.C1);
      // The XY and XZ rotations both leave J=(1,0,0). Only XZ
      // leaves a one in the high lane used by the next Z step.
      Check((It.ItResultI = 2) and (It.x = 2) and (It.y = 0) and
        (It.z = -0.5 * Axis), 'ManowarBulb after _IntPowRotateC');
      Check((It.Dfree1 = 0.125) and (It.Dfree2 = -0.5) and
        (It.Deriv2 = 0.75), 'independent orbit fields');
    end;

    // Even a zero-weight callback is executed. The vector copy restores
    // the original point before the second callback, including both lanes.
    SetUp;
    It.maxIt := 1;
    It.fHybrid[0] := It.fHybrid[1];
    It.fHPVar[0] := It.fHPVar[1];
    PSingle(@It.nHybrid[0])^ := 0;
    PSingle(@It.nHybrid[1])^ := 1;
    doInterpolHybridPas(@It.C1);
    Check((It.ItResultI = 1) and (It.x = 2) and (It.y = 0) and (It.z = 0),
      'ManowarBulb after interpolation restore');
  finally
    FreeCF(@Bulb);
    FreeCF(@Power);
  end;
end;


procedure CheckCountChanges;
var
  CF: TCustomFormula;
  It: TIteration3Dext;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Addon: THeaderCustomAddon;
  Loop: Integer;
  D: Double;
  Escaped: Boolean;
  Power: array[0..2] of Double;
  M: TMCTparameter;

  procedure Prepare(const Name: String);
  begin
    IniCustomF(@CF);
    PutStringInCustomF(Tag, Name);
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'selector ' + Name);
    FillCustomVBufWithVars(@CF, Values);
    It := Default(TIteration3Dext);
    It.fHybrid[0] := ThybridIteration2(CF.pCodePointer);
    It.fHPVar[0] := CF.pConstPointer16;
    It.PVar := It.fHPVar[0];
    It.nHybrid[0] := Low(Integer) + 1;
    It.nHybrid[1] := 2;
    It.nHybrid[2] := 7;
  end;

  procedure Apply;
  begin
    It.fHybrid[0](It.x, It.y, It.z, It.w, @It.C1);
  end;

begin
  Addon := Default(THeaderCustomAddon);
  Addon.Formulas[0].iItCount := 1;
  Addon.Formulas[0].iFnr := 20;
  PutStringInCustomF(Addon.Formulas[0].CustomFname, '_CondLyapunov');
  Addon.Formulas[1].iItCount := 1;
  Addon.bHybOpt1 := $55;
  Check(PortableFormulaError(Addon) = '', 'unused trailing Lyapunov target');
  CheckHybridOptions(@Addon);
  Check(Addon.bHybOpt1 = $11, 'repeat stays before the unused target');
  Addon.Formulas[3].iItCount := 1;
  Check(PortableFormulaError(Addon) <> '', 'disabled interior Lyapunov target');
  Addon.Formulas[3].iItCount := 0;
  Addon.Formulas[2].iItCount := 1;
  // F2 and F3 are both counted. Move just the second write across the split.
  Addon.bOptions1 := 2;
  Addon.bHybOpt2 := 2;
  Addon.Formulas[0].iOptionCount := 3;
  Addon.Formulas[0].dOptionValue[1] := 2;
  Addon.Formulas[0].dOptionValue[2] := 2;
  Check(PortableFormulaError(Addon) = '', 'Lyapunov targets in first DE part');
  Addon.Formulas[0].dOptionValue[2] := 3;
  Check(PortableFormulaError(Addon) <> '', 'Lyapunov target across DE parts');
  Addon.bOptions1 := 0;
  Check(PortableFormulaError(Addon) = '', 'active Lyapunov targets');
  Addon.bOptions1 := 1;
  Check(PortableFormulaError(Addon) <> '', 'selector in interpolation');

  Prepare('_CondItcountR');
  It.Rout := 1;
  Apply;
  Check(It.nHybrid[1] = 0, 'lower radius boundary');
  It.Rout := 4;
  It.nHybrid[1] := Low(Integer) + 5;
  Apply;
  Check(It.nHybrid[1] = Low(Integer) + 1, 'upper radius and count flag');
  FreeCF(@CF);
  Prepare('_CondItcountSwX2');
  Apply;
  Check((It.bFirstIt = 1) and (It.nHybrid[1] = 0) and (It.nHybrid[2] = 0),
    'paired switch first step');
  Apply;
  Apply;
  Check((It.nHybrid[1] = 1) and (It.nHybrid[2] = 3), 'paired switch third step');
  FreeCF(@CF);
  Prepare('_CondLyapunov');
  Values[0] := 1;
  FillCustomVBufWithVars(@CF, Values);
  It.bFirstIt := 15;
  Apply;
  Check((It.nHybrid[1] = 1) and (It.nHybrid[2] = 0), 'Lyapunov step 16');
  Apply;
  Check(It.nHybrid[1] = 1, 'Lyapunov step 17');
  Apply;
  Check(It.nHybrid[2] = 1, 'Lyapunov step 18');
  FreeCF(@CF);
  Prepare('_CondLyapunovEx');
  Apply;
  Check((It.nHybrid[1] = 0) and (It.nHybrid[2] = 2), 'high repeat count');
  FreeCF(@CF);

  // A disabled F1 is a valid repeat point. F2 skips both powers on its
  // first visit, then enables F3 and F4 on its second visit.
  Prepare('_CondItcountSwX2');
  Values[0] := 2; Values[1] := 3; Values[2] := 0;
  Values[3] := 1; Values[4] := 1;
  Values[5] := 2; Values[6] := 4; Values[7] := 0;
  Values[8] := 1; Values[9] := 1;
  FillCustomVBufWithVars(@CF, Values);
  It.nHybrid[0] := 0;
  It.nHybrid[1] := Low(Integer) + 1;
  It.fHybrid[1] := It.fHybrid[0];
  It.fHPVar[1] := It.fHPVar[0];
  Power[0] := 1;
  for Loop := 2 to 3 do
  begin
    It.fHybrid[Loop] := ThybridIteration2(@HybridItIntPow2);
    It.fHPVar[Loop] := @Power[2];
    It.nHybrid[Loop] := 1;
  end;
  It.C1 := 2;
  It.MaxIt := 8;
  It.RStop := 256;
  It.EndTo := 3;
  doHybridPas(@It.C1);
  Escaped := (It.ItResultI = 2) and (It.x = 38);
  FreeCF(@CF);

  Prepare('_CondItcountR');
  Values[0] := 3; Values[1] := 4;
  FillCustomVBufWithVars(@CF, Values);
  It.EndTo := 1;
  It.C1 := 2;
  It.RStop := 256;
  It.MaxIt := 8;
  It.CalcSIT := True;
  It.SmoothItD := 17;
  M := Default(TMCTparameter);
  M.mMandFunction := doHybridPas;
  M.dRStop := 256;
  M.RStop3D := 4096;
  M.mctDEoffset := 0.001;
  M.mctDEoffset006 := M.mctDEoffset * 0.06;
  M.dDEscale := 0.0625;
  M.msDEstop := 0.5;
  D := CalcDEnoADE(@It, @M);
  Writeln('Selector repeat ', Escaped, ' stalled DE ', D, ' smooth ', It.SmoothItD);
  Check(Escaped, 'disabled first slot interrupted the second selector visit');
  Check((D = 0.125) and (It.Rout = 0), 'stalled numerical distance');
  Check(It.SmoothItD = 8, 'stalled smooth iteration count');
  FreeCF(@CF);

  Prepare('_CondItcountSwitch');
  It.EndTo := 1;
  It.MaxIt := 8;
  It.RStop := 1024;
  for Loop := 0 to 3 do
  begin
    It.C1 := 2;
    It.SMatrix4[0,0] := 1;
    It.CalcSIT := True;
    It.SmoothItD := 17;
    It.nHybrid[1] := 2;
    D := 0;
    case Loop of
      0: doHybridPas(@It.C1);
      1: D := doHybridPasDE(@It.C1);
      2: doHybrid4DPas(@It.C1);
      3: D := doHybrid4DDEPas(@It.C1);
    end;
    Check((D = 0) and (It.ItResultI = It.MaxIt) and (It.bFirstIt > 100)
      and (It.nHybrid[1] = 0) and (It.Rout = 0) and (It.SmoothItD = 8),
      'idle orbit bound, distance and coloring');
  end;
  FreeCF(@CF);
end;

procedure CheckSourceExample;
var
  CF: TCustomFormula;
  It: TIteration3Dext;
  Tag: array[0..31] of Byte;
  Values: array[0..15] of Double;
  Apply: ThybridIteration;
  I: Integer;
  A, Expected: Double;
begin
  IniCustomF(@CF);
  try
    PutStringInCustomF(Tag, 'JITTrigExample');
    Check(LoadCustomFormulaFromHeader(Tag, CF, Values), 'source example');
    Apply := ThybridIteration(CF.pCodePointer);
    Check(Assigned(Apply) and not CF.bCPmemReserved and
      (CF.iCFOptionCount = 1) and (Abs(Values[0] - 0.1) < 1e-14), 'scale default');
    for I := -8 to 8 do
    begin
      Values[0] := 0.125 * (I + 1);
      FillCustomVBufWithVars(@CF, Values);
      It := Default(TIteration3Dext);
      It.PVar := CF.pConstPointer16;
      It.x := (I - 3) / 4; It.y := -1; It.z := 2; It.w := 3;
      A := It.x * Values[0];
      Expected := (Exp(A) - Exp(-A)) * 0.5;
      Apply(It.x, It.y, It.z, It.w, @It.C1);
      Check((Abs(It.x - Expected) < 1e-12) and (It.y = -1) and
        (It.z = 2) and (It.w = 3), 'source expression');
    end;
  finally
    FreeCF(@CF);
  end;
end;

procedure CheckOptionRanges;
var
  Addon: THeaderCustomAddon;
  I: Integer;
begin
  Addon := Default(THeaderCustomAddon);
  with Addon.Formulas[0] do
  begin
    iFnr := 20;
    iItCount := 1;
    iOptionCount := 7;
    PutStringInCustomF(CustomFname, 'ABoxVSShapes');
    for I := 0 to 18 do
    begin
      dOptionValue[4] := I;
      Check((PortableFormulaError(Addon) = '') = (I in [1..17]), 'shape range');
    end;
    iOptionCount := 4;
    Check(PortableFormulaError(Addon) = '', 'omitted shape uses default');
    iOptionCount := 5;
    Check(PortableFormulaError(Addon) <> '', 'explicit out-of-range shape');
    PutStringInCustomF(CustomFname, 'TrifoxComplexAngles');
    dOptionValue[0] := 3;
    dOptionValue[3] := 2;
    Check(PortableFormulaError(Addon) = '', 'positive powers');
    dOptionValue[3] := 0;
    Check(PortableFormulaError(Addon) <> '', 'zero angle power');
    iOptionCount := 3;
    Check(PortableFormulaError(Addon) = '', 'omitted angle power');
    dOptionValue[0] := -1;
    Check(PortableFormulaError(Addon) <> '', 'negative radius power');
    iOptionCount := 0;
    Check(PortableFormulaError(Addon) = '', 'both powers omitted');
  end;
end;

procedure CheckFiles;
var
  Addon: THeaderCustomAddon;
  Temp, Folder, FileName, Original, Data: String;
  Stream: TFileStream;
  ID: TGUID;

  procedure WriteFormula(const S: String);
  begin
    Stream := TFileStream.Create(FileName, fmCreate);
    try
      Stream.WriteBuffer(S[1], Length(S));
    finally
      Stream.Free;
    end;
  end;

begin
  Addon := Default(THeaderCustomAddon);
  Addon.Formulas[0].iFnr := 20;
  Addon.Formulas[0].iItCount := 1;
  PutStringInCustomF(Addon.Formulas[0].CustomFname, '_Rotate');
  Check(PortableFormulaError(Addon) <> '', 'transform-only orbit');
  Addon.Formulas[1].iItCount := 1;
  Addon.Formulas[1].iFnr := 4;
  Check(PortableFormulaError(Addon) = '', 'transform then box');
  Addon.bOptions1 := 2;
  Check(PortableFormulaError(Addon) <> '', 'transform-only first hybrid');
  Addon := Default(THeaderCustomAddon);
  Addon.Formulas[0].iFnr := 20;
  Addon.Formulas[0].iItCount := 1;
  PutStringInCustomF(Addon.Formulas[0].CustomFname, 'Menger3');
  Addon.Formulas[0].iOptionCount := -1;
  Check(PortableFormulaError(Addon) <> '', 'negative option count');
  Addon.Formulas[0].iOptionCount := 10;
  Check(PortableFormulaError(Addon) = '', 'installed Menger3');
  Check(not CanLoadF('..\M3Formulas\Menger3'), 'path in formula name');
  Folder := IniDirs[3];
  Stream := TFileStream.Create(Folder + '\Menger3.m3f', fmOpenRead);
  try
    SetLength(Original, Stream.Size);
    Stream.ReadBuffer(Original[1], Length(Original));
  finally
    Stream.Free;
  end;
  Check(CreateGUID(ID) = 0, 'GUID');
  Temp := GUIDToString(ID);
  Check(CreateDir(Temp), 'new scratch folder');
  FileName := Temp + '\Menger3.m3f';
  try
    IniDirs[3] := Temp;
    Check(PortableFormulaError(Addon) <> '', 'missing stock file');
    Data := StringReplace(Original, #13#10, #10, [rfReplaceAll]);
    WriteFormula(StringReplace(Data, #10, #13#10, [rfReplaceAll]));
    Check(PortableFormulaError(Addon) = '', 'CRLF stock');
    WriteFormula(Data);
    Check(PortableFormulaError(Addon) = '', 'LF stock');
    Check(RenameFile(FileName, Temp + '\_Rotate.m3f'), 'rename stock');
    try
      Check(not CanLoadF('_Rotate'), 'other stock body under an allowed name');
    finally
      Check(RenameFile(Temp + '\_Rotate.m3f', FileName), 'restore stock');
    end;
    Data[Pos('[CODE]', Data) + 7] := 'Z';
    WriteFormula(Data);
    Check(PortableFormulaError(Addon) <> '', 'edited machine code');
    WriteFormula(StringOfChar('x', 8193));
    Check(not CanLoadF('Menger3'), 'oversized file');
    DeleteFile(FileName);
    FileName := Temp + '\JIT_IQ_Bulb.m3f';
    Stream := TFileStream.Create(Folder + '\JIT_IQ_Bulb.m3f', fmOpenRead);
    try
      SetLength(Data, Stream.Size);
      Stream.ReadBuffer(Data[1], Length(Data));
    finally
      Stream.Free;
    end;
    WriteFormula(Data);
    Check(CanLoadF('JIT_IQ_Bulb'), 'original source');
    WriteFormula(Data + #10 + '// edited');
    Check(not CanLoadF('JIT_IQ_Bulb'), 'edited source');
  finally
    IniDirs[3] := Folder;
    DeleteFile(FileName);
    RemoveDir(Temp);
  end;
end;

begin
  IniDirs[3] := 'M3Formulas';
  CheckFiles;
  CheckTransformIFS;
  CheckRotationOrder;
  Probe('Menger3', 2, 10, 0, 0,
    -0.640625, -1.296875, 0.375, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('SierpHilbert', 2, 12, 0, 0,
    -0.640625, -1.296875, -1.625, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MsltoeSym2', 0, 1, 0, 0,
    0.7331270741150443, -0.3566224764933628, -0.1275377165415196, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Amazing Surf', 11, 8, 0, 1,
    2.121992669533938, -0.4636623898986727, -2.7775494949892163, 6.75, 0.875, -0.15625, 0.1875, 1.5);
  Probe('Amazing Surf 2', 2, 7, 5, 0,
    0.7229809976247031, -0.15625, -4.22105106888361, 10.945368171021377, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('ABoxMod1', 2, 7, 0, 1,
    1.5428650442477876, 1.7811946902654867, 3.4724557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, 2);
  Probe('ABoxVaryScale2', 11, 6, 0, 1,
    2.75, -1.15625, -3.4375, 9, 0.875, -0.15625, 0.1875, 2);
  Probe('GeneralQuat', 4, 8, 0, 0,
    -0.105224609375, 0.845458984375, 0.25634765625, 0.203125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('ABoxModKali', 2, 5, 4, 0,
    1.9817708333333335, 1.40625, 0.3828125, 4.6875, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_AbsY', -1, 1, 0, 0,
    0.234375, 0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_Rotate', -1, 3, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_RotateC', -1, 3, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_FlipXYc', -1, 1, 0, 0,
    -0.125, 0.234375, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_JuliaSets', -1, 2, 0, 0,
    -0.6875, 0.3125, -0.75, 1.125, 0, 0, 0, -0.8125);
  Probe('_updateC2', -1, 7, 0, 0,
    0.875, -0.125, 0.1875, 1.125, 0.234375, -0.15625, -0.453125, -0.8125);
  Probe('_PartlyJuliaRoff', -1, 4, 1, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.1875, 0.15625, -0.5625, -0.8125);
  Probe('_SphereFolding1', -1, 1, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('ABoxSmoothFold', 11, 8, 1, 1,
    2.5645744991682053, -1.0564298486324102, -3.1430671991988675, 8.101185989333528, 0.875, -0.15625, 0.1875, 2);
  Probe('koch_surf', 2, 14, 2, 0,
    0.09374999989999994, 0.25, -0.13541666659999985, 2.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('TgladTetra', 0, 2, 7, 0,
    1.1020073592894148, -0.29654695036131784, 0.11754576166195023, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_Scaling', 2, 1, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_FoldingOct', -1, 0, 0, 0,
    0.453125, 0.234375, 0.125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_addC', -1, 3, 0, 0,
    1.109375, -0.28125, -0.265625, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_AmazingBox', 2, 2, 0, 0,
    1.6991150442477876, -0.9061946902654867, -3.2849557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_FoldingTetra3d', -1, 2, 0, 0,
    0.453125, 0.234375, 0.125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_helispiral', -1, 8, 1, 0,
    0.23507441341615457, -0.12367967004342648, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_invcylindrical', -1, 0, 0, 0,
    0.232546328256874, -0.02922064063716274, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_ngon', -1, 6, 2, 0,
    -0.234375, 0.4899573262537283, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_PolyFold-sym', -1, 5, 2, 0,
    -0.234375, 0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_PolyFolding', -1, 5, 2, 0,
    -0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_recFold', -1, 5, 2, 0,
    0.234375, -0.125, 2.546875, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalX2', -1, 1, 0, 0,
    1.3617021276595744, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalX3b', -1, 4, 0, 0,
    0.4998982107379318, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalY3b', -1, 4, 0, 0,
    0.234375, -0.26868974643132515, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_RotatedFolding', -1, 4, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_ScaleC4d', 5, 2, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_SinY', -1, 5, 0, 0,
    0.234375, -0.12467473338522769, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_Transform', -1, 8, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.234375, -0.125, -0.453125, -0.8125);
  Probe('_Translate', -1, 3, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_TranslateC4d', -1, 8, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_updateC', -1, 2, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.234375, -0.125, -0.453125, -0.8125);
  Probe('ABoxPlatinumB', 2, 15, 0, 0,
    2.5741150442477876, -1.0624446902654867, -3.0974557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('ABoxSphereOffset4d', 5, 8, 0, 0,
    1.34375, -0.40625, -0.71875, 1.3125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('ABoxVSShapes', 11, 7, 3, 1,
    1.5058247053306806, -0.49268984284302964, -1.0320944303059825, 3.0279585855872666, 0.875, -0.15625, 0.1875, 2);
  Probe('Aexion1', 4, 1, 0, 1,
    1.2991015625000002, 0.1393359375000002, 2.7428515625000003, -0.2106640624999999, -0.4437500000000001, -0.8187500000000001, -0.1312500000000001, -0.8125, -0.5062500000000001);
  Probe('ASurfMod1', 2, 10, 0, 1,
    1.5428650442477876, 1.7811946902654867, -3.0974557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, 2);
  Probe('ATetraVS', 11, 9, 0, 1,
    1.7883863226668475, -0.6433893720889875, -1.5783798040172183, 4.384253606658721, 0.875, -0.15625, 0.1875, 1.7320508075688772);
  Probe('Benesi3Pow2', 0, 0, 0, 0,
    0.708984375, 0.032922514230734605, 0.07453211505397574, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('CantorIFS', 2, 10, 0, 0,
    -1.296875, -1.625, -0.640625, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('DodecahedronIFS', 2, 10, 3, 0,
    0.0002780271230368688, 0.41050013436450555, -0.4992846072414675, 2.9587499999999998, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('genIFS', 2, 10, 0, 0,
    1.55003222823143, 1.2004766039550305, 1.4874516367912294, -1.8, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('IcosahedronIFS', 2, 10, 3, 0,
    0.19400637289060468, -0.18783259744144062, 0.0033559647069932095, 2.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('IdesFormula', 0, 5, 0, 0,
    0.8194580078125, -0.12969970703125, 0.3575439453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('KaliLinCombSSE2sm', 0, 1, 1, 1,
    0.44625337565989837, 0.38668182568276616, 0, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('koch_cube', 2, 9, 3, 0,
    -0.640625, -1.296875, 0.375, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('koch_oct', 2, 11, 0, 0,
    0.25, 0.46875, -0.09375, 2.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Makin4D p2a', 4, 1, 0, 0,
    1.8844433998962655, 0.8143775933609958, 0.25634765625, 0.203125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Mandalex', 2, 10, 0, 0,
    2.5741150442477876, -1.0624446902654867, -3.0974557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MengerHyper', 2, 11, 0, 0,
    -0.4966196340931335, -1.1981971381830046, 0.5192084024683152, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MengerIFS', 2, 7, 0, 0,
    -0.640625, -1.296875, 0.375, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MengerIFSplus', 2, 10, 0, 0,
    -0.640625, -1.296875, 0.375, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MengerKochV2', 2, 12, 0, 0,
    -0.640625, 0.703125, -0.29166666666665997, 3.375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MixPinski4', 6, 11, 0, 0,
    -0.53125, -0.09375, 0.25, 1.75, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('MixPinski4ex', 6, 15, 0, 0,
    -0.53125, -0.09375, 0.25, 1.75, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('OctahedronIFS', 2, 10, 0, 0,
    -0.09375, -0.25, -0.46875, 2.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('PseudoXDB', 0, 1, 0, 0,
    1.0091050091911764, -0.3561580882352941, 0.322265625, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Quadrat3D', 0, 5, 0, 0,
    0.7999229563148789, -0.044333910034602075, 0.42822265625, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Riemann2', 0, 11, 2, 0,
    0.9242754381628165, -0.16072754934960326, -0.16201054452482874, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Sierpinski3alt', 2, 10, 0, 0,
    -0.09375, -0.53125, -0.75, 2.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('Sierpinski4ex', 6, 15, 0, 0,
    -0.09375, -0.53125, -0.75, 1.25, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('TrifoxComplexAngles', 0, 7, 0, 0,
    1.0356037576411412, -0.0021421949808316217, 0.024508011309095867, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_FlipXZc', -1, 1, 0, 0,
    -0.453125, -0.125, 0.234375, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_FlipYZc', -1, 1, 0, 0,
    0.234375, -0.453125, -0.125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalY2', -1, 1, 0, 0,
    0.234375, -1.6, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalZ2', -1, 1, 0, 0,
    0.234375, -0.125, -1.0491803278688525, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalX3', -1, 1, 0, 0,
    0.6382978723404256, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalY3', -1, 1, 0, 0,
    0.234375, -0.4, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalZ3', -1, 1, 0, 0,
    0.234375, -0.125, -0.9508196721311475, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_reciprocalZ3b', -1, 4, 0, 0,
    0.234375, -0.125, -0.9522654037789438, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_LogX', -1, 4, 0, 0,
    -0.7478368763081485, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_LogY', -1, 4, 0, 0,
    0.234375, 1.0627921858649325, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_LogZ', -1, 4, 0, 0,
    0.234375, -0.125, 0.4085398523893658, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_SinhX', -1, 4, 0, 0,
    0.4021324766393811, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_SinhY', -1, 4, 0, 0,
    0.234375, 0.1313398165548508, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_SinhZ', -1, 4, 0, 0,
    0.234375, -0.125, 0.4317580559008874, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_HopSqrtX', -1, 4, 0, 0,
    0.4841229182759271, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_HopSqrtY', -1, 4, 0, 0,
    0.234375, -0.3535533905932738, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_HopSqrtZ', -1, 4, 0, 0,
    0.234375, -0.125, -0.673145600891813, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_NeoSqrX', -1, 4, 0, 0,
    -0.179443359375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_NeoSqrY', -1, 4, 0, 0,
    0.234375, -0.140625, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_NeoSqrZ', -1, 4, 0, 0,
    0.234375, -0.125, -0.658447265625, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_CelticMode', -1, 4, 0, 0,
    1.515625, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_skew', -1, 2, 0, 0,
    -1.65234375, -2.01171875, -2.33984375, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_juliax2', -1, 7, 0, 0,
    -1.765625, -0.125, -0.453125, 1.125, -1.0, 0.0, 0.0, -0.8125);
  Probe('_PartlyJulia', -1, 9, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_MaxClipping', -1, 3, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('_SphereFolding2', -1, 1, 0, 0,
    0.6580711759630945, -0.3509712938469837, -1.272270940195316, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_BPolygonFromCircle', -1, 1, 1, 0,
    0.234375, -0.12049907727575934, -0.4368091551246276, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_BPolygonToCircle', -1, 1, 1, 0,
    0.234375, -0.12966904272837335, -0.47005027989035336, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('KaliDucks', 0, 2, 0, 0,
    1.8125, 0.34375, 2.0, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_hopalong', -1, 6, 0, 0,
    0.4911878771933118, -0.634375, -0.49, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_hopalm1', -1, 6, 0, 0,
    0.4911878771933118, -0.634375, -0.49, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_hopalm2', -1, 6, 0, 0,
    0.23787391275767383, -0.634375, -0.49, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_BSkewXmaxV1', -1, 9, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_SinApprox', -1, 5, 3, 0,
    0.234375, -0.1247106481481481, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_PlusSinApp', -1, 6, 3, 0,
    0.234375, -0.5643417923538775, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_ngon2', -1, 5, 2, 0,
    0.125, 0.41724277429296874, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_BenesiSpheric', -1, 1, 0, 0,
    0.21383588465526265, -0.1183056830473506, -0.42885810104664596, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_BenesiUnSpheric', -1, 1, 0, 0,
    0.1699750004898091, -0.0873891444009332, -0.31678564845338286, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_sphereinv', 1, 6, 0, 0,
    0.8495575221238938, -0.45309734513274336, -1.6424778761061947, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_BPolyhedronFromSphere', -1, 2, 1, 0,
    0.20817601011467518, -0.10702940642034134, -0.38798159827373735, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_BPolyhedronToSphere', -1, 2, 1, 0,
    0.2618944030510155, -0.1448942785687209, -0.5252417598116133, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_boxtiling', -1, 4, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_cylripple', 0, 9, 0, 0,
    0.8021050112161578, -0.14323303771717105, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_invbisp', -1, 1, 1, 0,
    -0.9378428912051495, -1.8477943150111, -0.4899573262537283, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_invtorical', -1, 1, 0, 0,
    1.7518490062017842, -0.22012882613329265, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_DonutTransform', -1, 3, 0, 0,
    -0.704556508023703, -0.6694499207735098, -0.953125, 13.65087890625, 0.06389467839071628, -1.1870675435091438, -0.3125, -0.8125, 9.214464142783129);
  Probe('HalfOctIFS', 2, 10, 0, 0,
    0.90625, -0.25, -0.53125, 2.25, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Sierpinski3', 2, 10, 0, 0,
    -0.09375, -0.53125, -0.75, 2.25, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('OctaFullIFS', 2, 10, 0, 0,
    -0.53125, 0.25, 0.90625, 2.25, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MengerKoch', 2, 12, 0, 0,
    -1.859375, 0.203125, 0.375, 3.375, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('JCube3', 2, 8, 0, 0,
    -1.1124368649999998, -0.32027304062499984, -0.8483822568749999, 2.715990255, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('CrossBiFold', 2, 12, 0, 0,
    0.25, 1.46875, -0.09375, 2.25, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('OctKoch', 2, 13, 0, 0,
    1.96875, -0.25, -1.40625, 2.25, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('SierpinskiFull', 2, 13, 0, 0,
    -0.53125, -0.09375, -0.75, 2.25, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MengerSmt', 2, 9, 1, 0,
    -0.6062011587772345, -1.2206958621600712, 0.33334352378668275, 3.375, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('DodecahedronIFSex', 2, 12, 0, 0,
    -1.0757333191850795, -0.577683561110123, -0.9274009922999006, 2.9587499999999998, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('ABoxMod4d', 5, 3, 1, 0,
    1.34375, -0.40625, -0.71875, 1.8125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375, 7.5);
  Probe('ABoxVaryScale4d', 5, 6, 0, 1,
    1.34375, -0.40625, -0.71875, 1.3125, 0.875, -0.15625, 0.1875, 2.0, -0.4375, 7.5);
  Probe('Sierpinski4', 6, 11, 0, 0,
    -0.09375, -0.53125, -0.75, 1.25, 0.875, -0.15625, 0.1875, -0.8125, -0.4375, 7.5);
  Probe('Menger4', 6, 11, 0, 0,
    -0.640625, 1.375, 0.703125, -0.625, 0.875, -0.15625, 0.1875, -0.8125, -0.4375, 11.25);
  Probe('Octahedron4', 6, 11, 0, 0,
    0.46875, -0.09375, 2.25, 0.25, 0.875, -0.15625, 0.1875, -0.8125, -0.4375, 7.5);
  Probe('HalfOct4a', 6, 11, 0, 0,
    -0.46875, -0.75, 0.75, 0.40625, 0.875, -0.15625, 0.1875, -0.8125, -0.4375, 7.5);
  Probe('HalfOct4b', 6, 11, 0, 0,
    -0.46875, -0.75, -0.59375, 1.75, 0.875, -0.15625, 0.1875, -0.8125, -0.4375, 7.5);
  Probe('Menger4ex', 6, 15, 0, 0,
    -0.640625, 1.375, 0.703125, -0.625, 0.875, -0.15625, 0.1875, -0.8125, -0.4375, 11.25);
  Probe('_CondItcountR', -1, 6, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_CondItcountSwitch', -1, 5, 0, 1,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_CondItcountSwX2', -1, 10, 0, 1,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_CondLyapunov', -1, 5, 0, 1,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_CondLyapunovEx', -1, 5, 0, 1,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('ABoxMod2', 2, 5, 0, 0,
    2.75, -1.15625, -3.4375, 9.0, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('AmazingBox2', 2, 12, 0, 0,
    1.8069203596660244, -0.48508750802825945, -1.0045359666024405, 2.959537572254335, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Mandalay-KIFS', 2, 9, 0, 0,
    4.159955752212389, 1.5428650442477876, 1.0936946902654867, 8.15575221238938, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('ABoxPlatinum', 2, 15, 0, 0,
    2.5741150442477876, -1.0624446902654867, -3.0974557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_AmazingBoxSSE2', 11, 3, 4, 0,
    1.6991150442477876, -0.9061946902654867, -3.2849557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('ABoxVaryScale', 11, 5, 0, 1,
    2.574115044247787, -1.0624446902654865, -3.0974557522123884, 8.155752212389379, 0.875, -0.15625, 0.1875, 2.0, -0.4375);
  Probe('ABoxVS_icen2', 11, 9, 0, 1,
    2.75, -1.15625, -3.4375, 9.0, 0.875, -0.15625, 0.1875, 2.0, -0.4375);
  Probe('ABoxVSWavy', 11, 9, 0, 1,
    2.2969423401020013, -0.9146192480544006, -2.5615885241972025, 6.825323232489605, 0.875, -0.15625, 0.1875, 2.0, -0.4375);
  Probe('ABoxVS_icen1', 11, 9, 0, 1,
    2.0741150442477876, -1.0624446902654867, -3.0974557522123893, 8.15575221238938, 0.875, -0.15625, 0.1875, 2.0, -0.4375);
  Probe('ATetraVS2', 11, 5, 1, 1,
    -1.687875, -0.86325, 1.5131249999999998, 6.3629999999999995, 0.875, -0.15625, 0.1875, 1.414, -0.4375);
  Probe('ASurfSmoothFold', 11, 11, 1, 1,
    2.608899055916609, -1.0800453049524006, -3.161079147714586, 8.313713746050006, 0.875, -0.15625, 0.1875, 2.0, -0.4375);
  Probe('_Exp4D', 4, 0, 1, 0,
    0.4352983258616596, -0.12167380605189579, -0.4410675469381222, 1.0950642544670621, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_Log4D', 4, 0, 3, 0,
    0.21637925119929668, -0.14157098685123048, -0.5131948273357105, 1.2741388816610744, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_setw', 4, 5, 0, 0,
    0.234375, -0.125, -0.453125, 0.234375, 0.875, -0.15625, 0.1875, -0.8125, 0.234375);
  Probe('hyperd_1', 4, 5, 0, 0,
    -1.6921822825110553, 0.44754771764564794, 2.00304803114841, -5.622653875781623, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_Sin4Dplus', 4, 5, 2, 0,
    0.6409867152004558, -0.23103888956832194, -0.837515974685167, 2.0793500061148973, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_Atan4D', 4, 5, 3, 0,
    1.6996600924633125, -0.13916862126263282, -0.5044862520770439, 1.2525175913636954, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Makin4D p4a', 4, 1, 0, 0,
    0.9355881116661325, 1.3885157889087296, -0.9171209795939972, 0.9895002259060555, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Barnsley2_4Dc', 4, 8, 0, 0,
    0.6533203125, -0.71142578125, -0.0439453125, 0.49169921875, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Barnsley2_4Dnc', 4, 8, 0, 0,
    1.6376953125, -0.31494140625, -0.3955078125, 0.35009765625, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('PG-bulb', 4, 3, 0, 0,
    2.5857199290453403, 5.950309141510905, -6.990459861461483, 1.5566202592633356, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Barnsley4Dc2', 4, 9, 2, 0,
    0.108154296875, -0.2318878173828125, -0.2910614013671875, 0.102783203125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Makin4D p8a', 4, 1, 0, 0,
    1.0921718328198775, 0.682640007036273, -4.355116058010194, -3.677342899905725, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Barnsley4Dc', 4, 9, 2, 0,
    -1.0966796875, -0.39892578125, -0.4189453125, 1.36669921875, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Barnsley4Dnc', 4, 9, 2, 0,
    -0.1123046875, -0.00244140625, -0.7705078125, 1.22509765625, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Magnet4D', 4, 5, 1, 0,
    0.09287044289535465, -0.07395463166546083, 0.04150636075835679, 1.2047088228704794, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_Tanh4D', 4, 5, 1, 0,
    1.3926829278571948, -0.18991534979182265, -0.6884431429953572, 1.7092381481264038, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('QuatPow', 4, 9, 3, 0,
    -0.556640625, -0.21484375000000006, -0.024902343750000194, 0.5273437500000004, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_coordvspow', 4, 7, 2, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('QuadrayBrot', 4, 0, 0, 0,
    -0.073974609375, -0.527587890625, 0.099853515625, 1.845458984375, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Beth1241', 4, 1, 5, 0,
    -1.1175900269299746, 0.7639997005462646, 5.679664423689246, -5.228841543197632, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Beth2422', 4, 1, 5, 0,
    6.151275053620338, -3.0460025370121, -8.962829008698463, 3.892874151468277, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Beth1661dual', 4, 1, 6, 0,
    -0.435381121910285, 0.20651960585490559, 4.99468029804767, 0.6314237588731986, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('ManowarBulb', 0, 7, 0, 1,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_DEComb_ISph_Plane', 0, 7, 0, 1,
    13.5929203539823, -7.249557522123894, -26.279646017699115, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('IQ-bulb old', 0, 5, 1, 0,
    0.8715923757084354, -0.15824462062749944, 0.18326161961124013, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MagVsXYZabs2', 0, 7, 1, 0,
    0.20374368924606884, -0.12271976300388021, 0.32100477541023387, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MagVsXYZabs3', 0, 7, 0, 0,
    -0.1178870597935712, -0.24123498900787763, 0.6424909419034429, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MagVsXYZmsw', 0, 7, 0, 0,
    -0.1178870597935712, -0.24123498900787763, 0.6424909419034429, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('IQ_NormBulb_NoYZ', 0, 5, 1, 0,
    0.8780707232803321, -0.004101605892946457, 0.002702178882773042, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('IQ_PineTree_NoYZ', 0, 5, 1, 0,
    0.8700882852672862, -0.001689357801601899, 0.002564256555522567, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('IQ-bulb', 0, 5, 1, 0,
    0.8784076242915646, -0.15824462062749944, 0.18326161961124016, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('IQ_NormBulb', 0, 5, 1, 0,
    0.8780707232803321, -0.16035160589294645, 0.19020217888277305, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('IQ_PineTree', 0, 5, 1, 0,
    0.8700882852672862, -0.1579393578016019, 0.19006425655552256, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MandelView', 0, 2, 0, 0,
    0.8760880938617268, -0.15848682570155678, 0.18226865737990153, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MagVsXYZabs', 0, 7, 1, 0,
    0.20374368924606884, 0.12271976300388021, 0.6960047754102339, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MagVsXYZ', 0, 7, 0, 0,
    0.10384367781612576, -0.23776347022890076, 0.5198774470490641, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MsltoeFoldQuat', 0, 0, 0, 0,
    1.009765625, -0.36865234375, 0.30078125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MsltoeSym3', 0, 1, 0, 0,
    0.7331270741150442, -0.35662247649336287, 0.0599622834584804, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('MsltoeSym4', 0, 3, 0, 0,
    1.009765625, -0.36865234375, 0.07421875, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Msltoe_Sym', 0, 0, 5, 0,
    0.7331270741150442, -0.2837877165415196, -0.012872476493362817, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Makin3D-3-4', 0, 3, 0, 0,
    0.708984375, -0.3641871363195539, -0.037182597779052556, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Makin-NSR-tri', 0, 2, 0, 0,
    0.8947515410435675, -0.2985474620930805, 0.16857320059974631, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Aex-TorusPow', 0, 5, 2, 0,
    3.7615918277984197, -3.0008190173067772, 8.152617243974962, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Aex-Octo', 0, 2, 0, 0,
    0.74224853515625, -0.005859375, 0.0625, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Ruckerbulb', 0, 5, 1, 0,
    0.7861883300562528, -0.023859933003109735, -0.03765445444418389, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Quad3Db', 0, 6, 0, 0,
    0.9500770436851211, -0.3357482698961938, -0.13427734375, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Quintic', 0, 5, 2, 0,
    0.8530497513711452, -0.13306836783885956, 0.148348581045866, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Beth1522', 0, 0, 5, 0,
    0.8821404495545235, -0.15374217675812263, 0.17448157335106, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Beth651', 0, 0, 8, 0,
    0.8810642612756331, -0.1566544561376142, 0.1907482609736348, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Beth1032', 0, 0, 13, 0,
    0.8815093465138486, -0.16633012480261516, 0.17409241154222593, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Fuzzy', 0, 2, 0, 0,
    0.8749187007519009, -0.15632121989577508, 0.18744422141997094, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Riemann', 0, 1, 0, 0,
    0.8748899311028984, -0.15073783442505007, 0.1892771321256899, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_RotateRnd', -1, 6, 3, 1,
    0.2596491457494571, -0.20750801535116548, -0.4066960178396116, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_TranslateRnd', -1, 6, 2, 1,
    0.28483899999999995, -0.28144800000000003, 0.002866999999999953, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_RotatePlaneOnIts', -1, 4, 1, 1,
    0.2332752587808684, -0.1270405221404528, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_RotateXYonIts', -1, 4, 1, 1,
    0.2332752587808684, -0.1270405221404528, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_gnarl2D_2fast', -1, 6, 6, 0,
    -0.041100478846443744, 0.31746948566833033, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_dynamicfast', -1, 5, 6, 0,
    0.19898274697844104, -0.23721350670417846, -0.5283681451178163, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_gnarl2Dfast', -1, 5, 5, 0,
    0.32938190687449065, -0.2213618834258197, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_gnarl3Dfast', -1, 6, 5, 0,
    0.23170000432472554, -0.2213618834258197, -0.3787430931255094, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_RotateXYonItsP', -1, 6, 1, 1,
    0.20782517577344178, -0.16542471683438972, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('GenIntPower', 0, 10, 3, 0,
    0.8768710072140166, -0.15809376921631077, 0.1823372361895963, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_IntPowRotateC', -1, 10, 3, 0,
    0.234375, -0.125, -0.453125, 1.125, -0.01311699288107506, 0.08279286730336034, 0.9045267260404392, -0.8125, -0.4375);
  Probe('BT1Pine', 0, 6, 3, 0,
    1.7717121024180553, -0.4830173159876018, -0.2965940186734478, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('BT1Pinegon', 0, 12, 4, 0,
    1.7717121024180553, 0.4830173159876018, 0.2965940186734478, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('TalisTpx', 0, 8, 0, 0,
    0.8782706481942479, -0.15887943400544782, 0.1784819004769377, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('TgladTetra2', 0, 2, 7, 0,
    1.1052826313528954, -0.03161737665883252, 0.27436650568534127, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('BT1Pinehedron', 0, 13, 4, 0,
    1.7717121024180553, 0.4830173159876018, 0.2965940186734478, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('TgladDihed2', 0, 2, 7, 0,
    0.6832047150754139, -0.0023588281175834225, 0.06243502964039188, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('TgladDihed', 0, 2, 7, 0,
    1.0800055692315658, -0.09086441758578259, 0.3601459183128626, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('BulboxP-2', 0, 10, 0, 0,
    2.847877717200584, 1.3142178637519881, -6.138220103375363, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('Ikenagabulb', 0, 6, 1, 0,
    -0.8716549440060789, 0.3729320755223636, -0.3558278607876063, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_BStellahedron_F_Sphere', -1, 4, 2, 0,
    0.20817601011467518, -0.10702940642034134, -0.38798159827373735, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_FoldingIcosa', -1, 3, 3, 0,
    0.5015116836327759, 0.15608370127927967, 0.0016779823534965738, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_FoldingInfy', -1, 4, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_kamtor', -1, 14, 0, 0,
    0.042321124070940394, 0.11643548133940416, -0.48906250000000007, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_kamtorcut', -1, 14, 2, 0,
    0.14640105828782612, 0.2077399367087983, -0.1359375, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_FoldingCTetra3d', -1, 3, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, 0.1875, -0.15625, -0.8125, -0.4375);
  Probe('_Fold45single', -1, 6, 1, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_Fold45double', -1, 6, 1, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_FoldingTetraKaleid', -1, 3, 1, 0,
    0.453125, 0.234375, 0.125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_PartlyJuliaR', -1, 11, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.33815133587532653, -0.06038416712059402, 0.07246100054471283, -0.8125, -0.4375);
  Probe('_GenCWarp', -1, 10, 1, 0,
    0.234375, -0.125, -0.453125, 1.125, -0.013116992881074943, 0.08279286730335962, 0.9045267260404449, -0.8125, -0.4375);
  Probe('General', 0, 11, 1, 0,
    0.8768710072140166, -0.15809376921631077, 0.1926627638104037, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_MobiusTpx', 0, 12, 2, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_IFS_tess', 0, 9, 4, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('_e_3Dtess', 0, 8, 5, 0,
    0.46875, -0.25, -0.90625, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  Probe('TetraFolding Pow2', 0, 12, 0, 0,
    0.7999229852828472, -0.044333953216665736, 0.4282226805190234, 1.125, 0.875, -0.15625, 0.1875, -0.8125, -0.4375);
  {$I expression_checks.inc}
  // Source examples use results from the original Pascal procedures.
  IniDirs[3] := 'EM_JIT_M3Formulas';
  Probe('JIT_EM_FLDmbrot_Xamari', 0, 5, 0, 0,
    -0.056640625, -0.21484375, 0.39990234375, 0.41015625, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_FLDmset_Naridar', 0, 5, 0, 0,
    1.474609375, 0.6953125, 0.61865234375, 0.41015625, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_Alter2', 0, 5, 0, 0,
    0.6103515625, -1.0556640625, -0.849609375, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_BoxBulb', 0, 6, 0, 0,
    -0.549121505857857, -1.14955284692626, 0.388803273113149, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_Electronics', 0, 6, 0, 0,
    -1.1875, -3.6015625, -2.083984375, 2.09375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_Eternal3Crystal', 0, 6, 0, 0,
    -0.5987548828125, 0.2529296875, 2.9984130859375, -1.7705078125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_EternalMbrot3', 0, 6, 0, 0,
    0.39276123046875, 0.07666015625, -3.38958740234375, -0.53662109375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_HyperCrystal', 0, 6, 0, 0,
    4.166015625, -3.40625, -1.724609375, 2.09375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_Hypercomplex', 0, 6, 0, 0,
    2.3984375, 2.9375, 0.025390625, 2.09375, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_MbrotQm4D', 0, 6, 0, 0,
    -3.7275390625, -0.234375, 0.791015625, 1.669921875, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_NewtonTri2', 0, 5, 0, 0,
    -0.2333984375, -1.0556640625, -0.787109375, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_NewtonTri3', 0, 5, 0, 0,
    1.26287841796875, 1.14981079101563, -0.106475830078125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_Onion', 0, 6, 0, 0,
    4.166015625, -0.234375, -0.849609375, 1.640625, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_OrdinaryQuat2', 0, 6, 0, 0,
    -3.7265625, -0.234375, -0.849609375, 1.640625, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_PilarsOfKhwarezmi', 0, 5, 0, 0,
    0.533584594726563, -0.443115234375, 1.55274963378906, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_Saturn', 0, 6, 0, 0,
    -126.751260593534, -126.631677657366, -68.8215639442205, -5.50572511553764, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_Slono2', 0, 5, 0, 0,
    -0.6923828125, 0.21875, 0.7587890625, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_StandartBulb', 0, 5, 0, 0,
    -0.469231523032006, 0.699475562283737, 1.5045166015625, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Fld_quatMbrot3', 0, 6, 0, 0,
    5.44647216796875, -0.82177734375, -2.97894287109375, 5.75244140625, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_NOTHING', 0, 0, 0, 0,
    0.234375, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_N_BoxBulb', 0, 1, 0, 0,
    0.876103731442054, -0.157323593477589, 0.186127186186565, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_N_ChudoBox', 0, 8, 5, 0,
    1.52248926872792, -0.501577609988226, -1.06431258620732, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_N_Domofractal', 0, 14, 0, 0,
    -0.546875, -0.640625, -0.375, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_N_ElazoBulb', 0, 6, 0, 0,
    2.18510591754483, -3.31540262429706, -5.38049842063897, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_N_HypercTricorn', 0, 1, 0, 0,
    1.974609375, -1.1171875, 0.25634765625, 0.640625, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_N_KalezoBox', 0, 10, 0, 0,
    -2.25700589970502, 1.3072087020649, 4.98993362831858, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_N_MbrotQm4D', 0, 0, 0, 0,
    -0.568603515625, -0.21484375, 0.50244140625, 0.47607421875, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_N_NewtonTri2', 0, 0, 0, 0,
    0.816650390625, -0.420166015625, -0.00927734375, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_N_NewtonTri3', 0, 0, 0, 0,
    0.717140197753906, -0.299976348876953, 0.200809478759766, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_N_SlonoBrot2', 0, 0, 0, 0,
    1.126708984375, -0.328125, 0.377197265625, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Transf_Fisheye2', 0, 1, 0, 0,
    0.262684354433488, -0.140098322364527, -0.507856418571411, 1.26088490128074, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_Transf_Fisheye8', 0, 1, 0, 0,
    0.249034907657957, -0.132818617417577, -0.481467488138717, 1.19536755675819, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_U_GilgamesHead', 0, 0, 0, 0,
    -0.0447078166261686, -0.0363970866768967, 0.0443984269995637, -0.000106091311079466, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_U_Superseed_Lp', 0, 6, 0, 0,
    0.381738484179498, -0.203593858229066, -0.738027736080364, 1.83234472406159, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_U_Swirl3D', 0, 3, 0, 0,
    -0.619544433396014, 0.0318830354431839, -0.199947569574278, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_U_SwirlBox', 0, 5, 0, 0,
    -0.566928629214726, 0.985570990548614, 1.19544511088002, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_EM_U_Techna_transform', 0, 1, 0, 0,
    0.177671370967742, -0.094758064516129, -0.343497983870968, 0.852822580645161, 0.875, -0.15625, 0.1875, -0.8125);
  IniDirs[3] := 'M3Formulas';
  Probe('JITBenesiPineTree', 0, 2, 3, 0,
    1.77171210241805, -0.483017315987604, -0.296594018673446, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JITTrigExample', 0, 1, 0, 0,
    0.0234396458261479, -0.125, -0.453125, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  Probe('JIT_IQ_Bulb', 0, 1, 0, 0,
    0.878407624291565, -0.158244620627499, 0.18326161961124, 1.125, 0.875, -0.15625, 0.1875, -0.8125);
  CheckExponentRange;
  CheckFoldControl('AmazingBox2');
  CheckFoldControl('ABoxPlatinum');
  CheckFoldControl('ABoxPlatinumB');
  CheckPackedDegrees;
  CheckSixAngles;
  CheckCountChanges;
  CheckManowarHybrids;
  CheckSourceExample;
  CheckOptionRanges;
  Writeln('PASS 348 stock callbacks with Win32 vectors, 40 Pascal sources, options and file selection');
end.
