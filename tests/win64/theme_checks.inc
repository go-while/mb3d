// Include in a disposable copy of Mandelbulb3D.lpr (see README.md).
// The screen must be visible and unobstructed. Use a fresh INI directory.
type
  TZoomProbe = class
    Clicks: Integer;
    procedure Click(Sender: TObject);
  end;

procedure TZoomProbe.Click(Sender: TObject);
begin
  Inc(Clicks);
end;

procedure CheckThemeUI;
var
  LogFile: TextFile;
  Failures, I, OldPos, ShortRail: Integer;
  Original, EditColor, SavedColor: TColor;
  SavedNumber: string;
  SavedUserChange: Boolean;
  P: TPoint;
  DC: HDC;

  procedure Check(OK: Boolean; const Name: string);
  begin
    if OK then WriteLn(LogFile, 'PASS ', Name)
    else begin WriteLn(LogFile, 'FAIL ', Name); Inc(Failures) end;
    Flush(LogFile);
  end;

  procedure Pump;
  var N: Integer;
  begin
    for N := 1 to 5 do begin Application.ProcessMessages; Sleep(20) end;
  end;

  procedure Snapshot(Form: TForm; const Name: string);
  var B: Graphics.TBitmap;
      Desktop: Graphics.TCanvas;
  begin
    Form.BringToFront;
    Pump;
    P := Form.ClientToScreen(Types.Point(0, 0));
    B := Graphics.TBitmap.Create;
    Desktop := Graphics.TCanvas.Create;
    try
      B.SetSize(Form.ClientWidth, Form.ClientHeight);
      Desktop.Handle := DC;
      B.Canvas.CopyRect(Types.Rect(0, 0, B.Width, B.Height), Desktop,
        Types.Rect(P.X, P.Y, P.X + B.Width, P.Y + B.Height));
      B.SaveToFile(Name + '.bmp');
    finally
      Desktop.Handle := 0;
      Desktop.Free;
      B.Free;
    end;
  end;

  function Pixels(C: Controls.TControl; Ink: TColor): Integer;
  var X, Y: Integer;
  begin
    Result := 0;
    P := C.ClientToScreen(Types.Point(0, 0));
    for X := 0 to C.ClientWidth - 1 do
      for Y := 0 to C.ClientHeight - 1 do
        if Windows.GetPixel(DC, X + P.X, Y + P.Y) = ColorToRGB(Ink) then Inc(Result);
  end;

  procedure CheckNavigator;
  var
    N: Integer;
    Zoom: TZoomProbe;
    SavedClick: TNotifyEvent;
    Before: array[0..15] of Double;

    procedure Wheel(C: TControl; Delta: Integer);
    var Pt: TPoint;
    begin
      Pt := C.ClientToScreen(Types.Point(C.Width div 2, C.Height div 2));
      Windows.SetCursorPos(Pt.X, Pt.Y);
      Pump;
      Windows.mouse_event(MOUSEEVENTF_WHEEL, 0, 0, DWORD(Delta), 0);
      Pump;
    end;

  begin
    with FNavigator do
    begin
      Show;
      Left := 20;
      Top := 30;
      BringToFront;
      if not Panel3.Visible then SpeedButton23Click(nil);
      if not Panel5.Visible then Button3Click(nil);
      for N := 1 to 50 do begin Pump; if not isCalculating then Break end;
      // Label all 16 slots so a lost wheel event or a stale range is visible.
      NaviHAddon.Formulas[0].iOptionCount := 16;
      NaviHAddon.Formulas[0].iItCount := 1;
      for N := 0 to 15 do
      begin
        PTCustomFormula(Mand3DForm.MHeader.PHCustomF[0]).sOptionStrings[N] := 'Row ' + IntToStr(N);
        Before[N] := NaviHAddon.Formulas[0].dOptionValue[N];
      end;
      SpeedButton26Click(SpinEdit2);
      Pump;
      Check(LabelF0.IsVisible and (LabelF0.Caption = 'Row 0'), 'Navigator formula panel ready');
      Wheel(LabelF0, -120);
      Check(LabelF0.Caption = 'Row 1', 'wheel over formula label');
      // Build up a real keyboard offset without starting a render of the
      // synthetic options. Scrolling must not carry this offset to row 2.
      bUserChange := False;
      TrackBarEx4.SetFocus;
      Windows.SendMessage(TrackBarEx4.Handle, WM_KEYDOWN, VK_RIGHT, 0);
      Windows.SendMessage(TrackBarEx4.Handle, WM_KEYUP, VK_RIGHT, 0);
      Pump;
      bUserChange := True;
      Check(TrackBarEx4.Position <> 0, 'keyboard offset before scrolling');
      Wheel(TrackBarEx4, -120);
      Check(TrackBarEx4.Position = 0, 'new option starts at neutral slider position');
      Check(LabelF0.Caption = 'Row 2', 'wheel over formula slider');
      Wheel(LabelV1, 120);
      Check(LabelF0.Caption = 'Row 1', 'reverse wheel over formula value');
      for N := 1 to 14 do Wheel(LabelF0, -120);
      Check((LabelF0.Caption = 'Row 13') and (LabelF2.Caption = 'Row 15'),
        'Navigator stops at final three options');
      Check(CompareMem(@Before, @NaviHAddon.Formulas[0].dOptionValue[0], SizeOf(Before)),
        'wheel preserves formula values');
      NaviHAddon.Formulas[0].iOptionCount := 2;
      SpeedButton26Click(nil);
      Wheel(LabelF0, -120);
      Check((LabelF0.Caption = 'Row 0') and not LabelF2.Visible and
            not ScrollBar1.Visible, 'shorter formula resets the option range');
      Zoom := TZoomProbe.Create;
      SavedClick := SpeedButton10.OnClick;
      try
        SpeedButton10.OnClick := Zoom.Click;
        Wheel(Image1, -120);
        Check(Zoom.Clicks = 1, 'wheel over render dispatches zoom');
      finally
        SpeedButton10.OnClick := SavedClick;
        Zoom.Free;
      end;
      Hide;
    end;
  end;

  procedure Choose(Index: Integer);
  begin
    with VisualThemesFrm do
    begin
      StylesCmb.ItemIndex := Index;
      StylesCmbChange(StylesCmb);
      Pump;
    end;
  end;

begin
  AssignFile(LogFile, 'theme.log');
  Rewrite(LogFile);
  Failures := 0;
  Mand3DForm.Show;
  Pump;
  if Mand3DForm.Timer5.Enabled then Mand3DForm.Timer5Timer(nil);
  Pump;
  DC := Windows.GetDC(0);
  try
    with VisualThemesFrm do
    begin
      Original := Mand3DForm.Color;
      // Keep auxiliary windows separate while moving the main form.
      FormsSticky[0] := 0;
      FormsSticky[1] := 0;
      EditColor := FormulaGUIForm.Edit1.Color;
      with FormulaGUIForm.Edit1 do
      begin
        SavedColor := Color;
        SavedNumber := Text;
        SavedUserChange := FormulaGUIForm.bUserChange;
        FormulaGUIForm.bUserChange := True;
        Color := clBlack;
        Text := 'invalid';
        Check(ColorToRGB(Font.Color) = $008080FF, 'visible error on black field');
        Text := SavedNumber;
        Check(Font.Color = clWindowText, 'valid number restores system ink');
        Color := SavedColor;
        FormulaGUIForm.bUserChange := SavedUserChange;
      end;
      LightAdjustForm.Show;
      LightAdjustForm.Left := 10;
      LightAdjustForm.Top := 40;
      Show;
      Left := 410;
      Top := 60;
      Pump;
      Check(StylesCmb.Items.Count = 8, 'system and seven themes');
      Check(SaveAndExitBtn.Top + SaveAndExitBtn.Height <= ClientHeight, 'dialog fits');
      if FileExists('restart.flag') then
        Check((IniVal[35] = 'Ocean') and (StylesCmb.ItemIndex = 1) and
              (Original = $00F2EADC), 'restored Ocean after restart')
      else if StylesCmb.Items.Count >= 8 then
      begin
        Snapshot(LightAdjustForm, 'system');
        if GetProcAddress(GetModuleHandle('ntdll.dll'), 'wine_get_version') <> nil then
          Check(Pixels(LightAdjustForm.TrackBar2, clGrayText) +
                Pixels(LightAdjustForm.TrackBar2, clHighlight) > LightAdjustForm.TrackBar2.Width * 2,
                'visible Wine system slider');
        FormulaGUIForm.Show;
        FormulaGUIForm.Left := 840;
        FormulaGUIForm.Top := 40;
        Pump;
        Check(Pos(#$E2#$80#$A2, FormulaGUIForm.TabControl1.Tabs[0]) > 0, 'active formula dot');
        Check(Pos(#$E2#$80#$A2, LightAdjustForm.TabControl1.Tabs[0]) > 0, 'enabled light dot');
        for I := 7 downto 1 do
        begin
          Choose(I);
          Check(Mand3DForm.Color <> Original, StylesCmb.Text + ' changes the main window');
          if I = 6 then
          begin
            Check(FTextBox.Panel1.Font.Color = $00F2F2F2, 'dark import prompt ink');
            MCForm.Timer3.Tag := 0;
            MCForm.Timer3Timer(nil);
            Check(MCForm.Label33.Font.Color = $00F2F2F2, 'reset warning uses dark theme ink');
            Left := 1190;
            Mand3DForm.Left := 300;
            Mand3DForm.Top := 40;
            Pump;
            LightAdjustForm.Left := 10;
            LightAdjustForm.Top := 40;
            FormulaGUIForm.Left := 1190;
            FormulaGUIForm.Top := 270;
            Snapshot(Mand3DForm, 'glossy');
            Snapshot(FormulaGUIForm, 'formula');
            Snapshot(LightAdjustForm, 'darklighting');
            Snapshot(VisualThemesFrm, 'darkchooser');
          end;
        end;
        SetCursorPos(4, 4);
        Snapshot(VisualThemesFrm, 'chooser');
        Check(Pixels(SaveAndExitBtn, $00FBF6ED) > 40, 'custom button face');
        Snapshot(LightAdjustForm, 'lighting');
        Check(Pixels(LightAdjustForm.TrackBar2, $009E6B00) > 40, 'visible Ocean slider');
        with LightAdjustForm.TrackBar2 do
        begin
          OldPos := Position;
          Position := Min;
          Pump;
          ShortRail := Pixels(LightAdjustForm.TrackBar2, $009E6B00);
          Position := Max;
          Pump;
          Check(Pixels(LightAdjustForm.TrackBar2, $009E6B00) > ShortRail + Width,
                'filled rail follows a jump from minimum to maximum');
          Windows.SendMessage(Handle, WM_KEYDOWN, VK_LEFT, 0);
          Windows.SendMessage(Handle, WM_KEYUP, VK_LEFT, 0);
          Pump;
          Check(Position < Max, 'native keyboard input moves the slider');
          Position := OldPos;
        end;
        if ColorToRGB(clWindowText) = $00FFFFFF then
          Check(FormulaGUIForm.Edit1.Color = clWindow, 'light system ink retains window background')
        else if ColorToRGB(clWindowText) = 0 then
          Check(FormulaGUIForm.Edit1.Color <> EditColor, 'numeric field surface');
        Check(IniVal[35] <> 'Ocean', 'preview does not save');
        CancelBtnClick(nil);
        Pump;
        Check((Mand3DForm.Color = Original) and (FormulaGUIForm.Edit1.Color = EditColor),
              'cancel restores original controls');
        Show;
        Choose(1);
        SaveAndExitBtnClick(nil);
        Pump;
        Show;
        Choose(3);
        Close;
        Pump;
        Check((Mand3DForm.Color = $00F2EADC) and (IniVal[35] = 'Ocean'), 'close restores saved choice');
        Show;
        DefaultThemeBtnClick(nil);
        Pump;
        Check(Mand3DForm.Color = Original, 'system default restores original colors');
        Close;
        Snapshot(Mand3DForm, 'main');
      end;
    end;
    if not FileExists('restart.flag') then CheckNavigator;
  finally
    Windows.ReleaseDC(0, DC);
    CloseFile(LogFile);
  end;
  Halt(Failures);
end;
