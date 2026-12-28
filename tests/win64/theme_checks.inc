// Include in a disposable copy of Mandelbulb3D.lpr (see README.md).
// The screen must be visible and unobstructed. Use a fresh INI directory.
procedure CheckThemeUI;
var
  LogFile: TextFile;
  Failures, I, OldPos, ShortRail: Integer;
  Original, EditColor: TColor;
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
  begin
    Form.BringToFront;
    Pump;
    P := Form.ClientToScreen(Types.Point(0, 0));
    B := Graphics.TBitmap.Create;
    try
      B.SetSize(Form.ClientWidth, Form.ClientHeight);
      Windows.BitBlt(B.Canvas.Handle, 0, 0, B.Width, B.Height, DC, P.X, P.Y, SRCCOPY);
      B.SaveToFile(Name + '.bmp');
    finally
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
      EditColor := FormulaGUIForm.Edit1.Color;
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
  finally
    Windows.ReleaseDC(0, DC);
    CloseFile(LogFile);
  end;
  Halt(Failures);
end;
