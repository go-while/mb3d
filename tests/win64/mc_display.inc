// Include in a disposable desktop build. Supply a v18 scene as mc-scene.txt.
type
  TMCImportProbe = class
    procedure KeepSceneColors(Data: PtrInt);
  end;

procedure TMCImportProbe.KeepSceneColors(Data: PtrInt);
var
  Dialog: TForm;
  C: TControl;
begin
  Dialog := Screen.ActiveForm;
  if (Dialog = nil) or not (fsModal in Dialog.FormState) then Exit;
  for C in Dialog.GetEnumeratorControls do
    if Pos('The amount of added diffuse and specular colors', C.Caption) > 0 then
    begin
      Dialog.ModalResult := mrNo;
      Exit;
    end;
end;

procedure CheckMCDisplay;
var
  ImportProbe: TMCImportProbe;
  LogFile: TextFile;
  Scene: TStringList;
  SceneTitle: string;
  Deadline: QWord;
  BusyWorkers, Row, I, X, Y, Samples, Mismatch, Blank, Failures: Integer;
  Raw, Expected: Cardinal;
  P: TPoint;
  DC: HDC;

  procedure Pump;
  begin
    Application.ProcessMessages;
    Sleep(10);
  end;

  procedure Check(OK: Boolean; const Msg: string);
  begin
    if OK then WriteLn(LogFile, 'PASS ', Msg)
    else begin WriteLn(LogFile, 'FAIL ', Msg); Inc(Failures) end;
    Flush(LogFile);
  end;

  procedure Capture(C: TControl; const Name: string);
  var B: Graphics.TBitmap;
      Desktop: Graphics.TCanvas;
      Origin: TPoint;
      N: Integer;
  begin
    for N := 1 to 10 do Pump;
    Origin := C.ClientToScreen(Types.Point(0, 0));
    B := Graphics.TBitmap.Create;
    Desktop := Graphics.TCanvas.Create;
    try
      B.SetSize(C.ClientWidth, C.ClientHeight);
      Desktop.Handle := DC;
      B.Canvas.CopyRect(Types.Rect(0, 0, B.Width, B.Height), Desktop,
        Types.Rect(Origin.X, Origin.Y, Origin.X + B.Width, Origin.Y + B.Height));
      B.SaveToFile(Name + '.bmp');
    finally
      Desktop.Handle := 0;
      Desktop.Free;
      B.Free;
    end;
  end;

  procedure Toolbar(W: Integer);
  begin
    with Mand3DForm do
    begin
      Width := W;
      Capture(Panel2, 'bar' + IntToStr(W));
      Check(((PageControl2.BoundsRect.Right <= GroupBox2.Left) or
            (PageControl2.BoundsRect.Bottom <= GroupBox2.Top)) and
            (GroupBox2.BoundsRect.Right <= GroupBox1.Left) and
            (GroupBox1.BoundsRect.Right <= Panel2.ClientWidth) and
            (GroupBox1.BoundsRect.Bottom <= Panel2.ClientHeight) and
            (CheckBox11.BoundsRect.Bottom <= GroupBox1.ClientHeight) and
            (SpeedButton21.BoundsRect.Bottom <= GroupBox1.ClientHeight) and
            (UpDown1.BoundsRect.Bottom <= GroupBox2.ClientHeight), 'toolbar ' + IntToStr(W));
    end;
  end;

  procedure Hint(const S, Name: string);
  var H: THintWindow;
      R: TRect;
      X, Y, Ink: Integer;
  begin
    H := Forms.HintWindowClass.Create(nil);
    try
      R := H.CalcHintRect(350, S, nil);
      Windows.OffsetRect(R, 90, 280);
      H.ActivateHint(R, S);
      Capture(H, Name);
      P := H.ClientToScreen(Types.Point(0, 0));
      Ink := 0;
      for Y := 3 to H.ClientHeight - 4 do
        for X := 3 to H.ClientWidth - 4 do
          if Windows.GetPixel(DC, P.X+X, P.Y+Y) <> Windows.GetPixel(DC, P.X+2, P.Y+2) then Inc(Ink);
      Check(Ink > 25, Name + ' has visible text');
    finally
      H.Free;
    end;
  end;

begin
  AssignFile(LogFile, 'display.log');
  Rewrite(LogFile);
  Failures := 0;
  DC := Windows.GetDC(0);
  Scene := TStringList.Create;
  ImportProbe := TMCImportProbe.Create;
  try
    Mand3DForm.Show;
    for I := 1 to 15 do Pump;
    if Mand3DForm.Timer5.Enabled then Mand3DForm.Timer5Timer(nil);
    Mand3DForm.Left := 10;
    Mand3DForm.Top := 40;
    Mand3DForm.BringToFront;
    Toolbar(779);
    Toolbar(1100);
    Hint('Open a m3c file', 'short-hint');
    Hint('First line' + #13#10 + 'Second line', 'long-hint');
    Scene.LoadFromFile('mc-scene.txt');
    Check(GetHeaderFromText(Scene.Text, Mand3DForm.MHeader, SceneTitle), 'load text scene');
    if SceneTitle = '' then Halt(20);
    Mand3DForm.TextParsLoadSuccess;
    Mand3DForm.Caption := SceneTitle;
    Mand3DForm.UpDown3.Position := 2;
    with MCForm do
    begin
      Show;
      Left := 35;
      Top := 60;
      BringToFront;
      Application.QueueAsyncCall(ImportProbe.KeepSceneColors, 0);
      Button3Click(nil);
      WriteLn(LogFile, SceneTitle, ' ', MCparas.Width, ' x ', MCparas.Height);
      Flush(LogFile);
      Capture(MCForm, 'imported');
      Timer1.OnTimer := nil; // stop after exactly one pass
      Button2Click(nil);
      Check(Button2.Caption = 'Stop rendering', 'MC started');
      Deadline := GetTickCount64 + 150000;
      repeat
        Pump;
        BusyWorkers := 0;
        for I := 1 to MCctstats.iTotalThreadCount do
          if MCctstats.CTrecords[I].isActive <> 0 then Inc(BusyWorkers);
      until (BusyWorkers = 0) or (GetTickCount64 > Deadline);
      Check(BusyWorkers = 0, 'MC pass finished');
      Button2Click(nil);
      Deadline := GetTickCount64 + 10000;
      repeat Pump until (not Timer2.Enabled) or (GetTickCount64 > Deadline);
      for I := 1 to 30 do Pump;
      Capture(MCForm, 'rendered');
      P := Image1.ClientToScreen(Types.Point(0, 0));
      Samples := 0;
      Mismatch := 0;
      Blank := 0;
      for Y := 1 to 10 do
        for X := 1 to 12 do
        begin
          I := X * MCparas.Width div 13;
          Row := Y * MCparas.Height div 11;
          Raw := PCardinal(PtrUInt(Image1.Picture.Bitmap.ScanLine[Row]) + 4*I)^;
          Expected := RGB((Raw shr 16) and 255, (Raw shr 8) and 255, Raw and 255);
          if (Raw and $FFFFFF = 0) or (Raw and $FFFFFF = $FFFFFF) then Inc(Blank);
          if Windows.GetPixel(Image1.Picture.Bitmap.Canvas.Handle, I, Row) <> Expected then Inc(Mismatch);
          if Windows.GetPixel(DC, P.X+I, P.Y+Row) <> Expected then Inc(Mismatch);
          Inc(Samples);
        end;
      WriteLn(LogFile, Samples, ' sample points, ', Blank, ' black/white, ', Mismatch, ' mismatches');
      Check(Blank < Samples div 2, 'scene produced colored samples');
      Check(Mismatch = 0, 'visible MC and canvas match raw pixels');
    end;
  finally
    Application.RemoveAsyncCalls(ImportProbe);
    ImportProbe.Free;
    Scene.Free;
    Windows.ReleaseDC(0, DC);
    CloseFile(LogFile);
  end;
  Halt(Failures);
end;
