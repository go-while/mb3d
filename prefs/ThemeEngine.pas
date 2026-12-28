unit ThemeEngine;

{$mode delphi}

interface

uses StdCtrls;

procedure ResetLabelInk(C: TLabel);
procedure ApplyAppTheme(Index: Integer);

implementation

uses
  Windows, Classes, Graphics, Controls, Forms, ExtCtrls, ComCtrls, Buttons,
  LMessages, ThemeColors, ThemeButtons, ThemeTracks, ThemeTabs;

type
  TThemeRole = (trIgnore, trSurface, trPanel, trField, trValue, trLabel, trButton, trSlider, trTabs);
  TAccessControl = class(TControl);
  TAccessWinControl = class(TWinControl);

  // Owned by the control, so a destroyed form cannot leave a stale reference.
  // Hook LCL messages rather than a particular HWND (handles can be recreated).
  TThemeBinding = class(TComponent)
  private
    FControl: TAccessControl;
    FRole: TThemeRole;
    FPrevious: TWndMethod;
    FColor, FApplied, FInk, FAppliedInk: TColor;
    FInherited, FParentFont, FHot: Boolean;
    FLastPosition: Integer;
    procedure DispatchControl(var Msg: TLMessage);
    procedure Draw(DC: HDC);
  public
    constructor Bind(C: TControl; Role: TThemeRole);
    destructor Destroy; override;
    procedure Apply;
  end;

var
  Current: Integer;
  Palette: TThemeColors;
  Wine: Boolean;

// Dynamic labels switch to red for a warning. A normal update must restore
// the active palette even if the warning was present when preview started.
procedure ResetLabelInk(C: TLabel);
var
  I: Integer;
  Binding: TThemeBinding;
begin
  for I := 0 to C.ComponentCount - 1 do
    if C.Components[I] is TThemeBinding then
    begin
      Binding := TThemeBinding(C.Components[I]);
      Binding.FInk := clWindowText;
      Binding.FAppliedInk := Palette.Text;
      C.Font.Color := Palette.Text;
      Exit;
    end;
  C.Font.Color := clWindowText;
end;

function RoleFor(C: TControl): TThemeRole;
begin
  Result := trIgnore;
  if C is TPageControl then Exit(trTabs);
  if C is TTrackBar then Exit(trSlider);
  if CanThemeButton(C) then Exit(trButton);
  // Only neutral surfaces and plain edits. Leave rendered images, swatches,
  // editor syntax, status colors and custom controls alone.
  if C.ClassType = TLabel then Exit(trLabel);
  if (C is TSpeedButton) and TSpeedButton(C).Flat and
     (TSpeedButton(C).Caption <> '') then Exit(trLabel);
  if (C.ClassType = TEdit) or (C.ClassType = TListBox) or
     ((C.ClassType = TComboBox) and not Assigned(TComboBox(C).OnDrawItem)) then
  begin
    if (C.Color <> clWindow) and (C.Color <> clDefault) then Exit;
    // Lighting's preset list uses Font.Color as a dirty flag. Numeric
    // validators set clMaroon/clWindowText while the user is typing.
    if ((C is TComboBox) and Assigned(TComboBox(C).OnDropDown)) or
       ((C is TEdit) and Assigned(TEdit(C).OnChange)) then Exit(trValue);
    Result := trField;
    Exit;
  end;
  if (C.Color <> clBtnFace) and (C.Color <> clDefault) then Exit;
  if C is TForm then Result := trSurface
  else if (C.ClassType = TPanel) or (C.ClassType = TTabControl) or
          (C.ClassType = TGroupBox) or (C.ClassType = TRadioGroup) or
          (C.ClassType = TTabSheet) then Result := trPanel;
end;

constructor TThemeBinding.Bind(C: TControl; Role: TThemeRole);
begin
  inherited Create(C);
  FRole := Role;
  FControl := TAccessControl(C);
  FColor := C.Color;
  FApplied := FColor;
  FInherited := FControl.ParentColor;
  FParentFont := FControl.ParentFont;
  FInk := FControl.Font.Color;
  FAppliedInk := FInk;
  if (FRole in [trButton, trSlider, trTabs]) or
     ((FRole = trPanel) and ((C is TTabControl) or (C is TTabSheet) or (C is TGroupBox))) then
  begin
    FPrevious := FControl.WindowProc;
    FControl.WindowProc := DispatchControl;
  end;
end;

destructor TThemeBinding.Destroy;
begin
  if Assigned(FPrevious) then FControl.WindowProc := FPrevious;
  inherited Destroy;
end;

procedure TThemeBinding.Apply;
var
  SystemInk: COLORREF;
begin
  if FRole in [trButton, trSlider, trTabs] then
  begin
    FHot := False;
    FControl.Invalidate;
    Exit;
  end;
  if ((FRole in [trField, trLabel]) or
      ((TControl(FControl) is TPanel) and (FControl.Caption <> ''))) and
     ((FInk = clWindowText) or (FInk = clBtnText) or (FInk = clDefault)) and
     (FControl.ParentFont or (FControl.Font.Color = FAppliedInk)) then
  begin
    if Current = 0 then
    begin
      FControl.Font.Color := FInk;
      FControl.ParentFont := FParentFont;
    end
    else FControl.Font.Color := Palette.Text;
    FAppliedInk := FControl.Font.Color;
  end;
  if FRole = trLabel then Exit;
  // A control may have been recolored by application logic since preview.
  if not FControl.ParentColor and (FControl.Color <> FApplied) then Exit;
  if Current = 0 then
  begin
    FControl.Color := FColor;
    FControl.ParentColor := FInherited;
  end
  else
    case FRole of
      trSurface: FControl.Color := Palette.Surface;
      trPanel: FControl.Color := Palette.Panel;
      trField: FControl.Color := Palette.Field;
      trValue:
        // Keep the system color pair together for light text on dark
        // Windows desktops. Validation code owns the foreground.
        begin
          SystemInk := ColorToRGB(clWindowText);
          if 299 * GetRValue(SystemInk) + 587 * GetGValue(SystemInk) +
             114 * GetBValue(SystemInk) >= 128000 then FControl.Color := clWindow
          else if Palette.OnAccent <> clWhite then FControl.Color := $00DFDFDF
          else FControl.Color := Palette.Field;
        end;
    end;
  FApplied := FControl.Color;
end;

procedure TThemeBinding.Draw(DC: HDC);
begin
  if FRole = trSlider then
    PaintThemeTrack(TTrackBar(TControl(FControl)), DC, Palette, FHot)
  else
    PaintThemeButton(FControl, DC, Palette, FHot);
end;

procedure TThemeBinding.DispatchControl(var Msg: TLMessage);
var
  Track: TTrackBar;
  Page: TAccessWinControl;
  R: TRect;
  Saved: Integer;
  Caption: WideString;
  PS: TPaintStruct;
  Wnd: HWND;
  DC: HDC;
begin
  if ((Current <> 0) or (Wine and (FRole = trSlider))) and
     not (csDestroying in FControl.ComponentState) then
    case Msg.Msg of
      CM_MOUSEENTER, CM_MOUSELEAVE:
        begin
          FHot := Msg.Msg = CM_MOUSEENTER;
          FControl.Invalidate;
        end;
      LM_PAINT:
        // Non-buffered Win32 buttons receive WM_PAINT with no DC. In that
        // case ButtonWndProc delegates BeginPaint/EndPaint to the control.
        if (Msg.WParam = 0) and (FRole = trButton) and
           (TControl(FControl) is TWinControl) and CanThemeButton(FControl) then
        begin
          Wnd := TWinControl(TControl(FControl)).Handle;
          DC := Windows.BeginPaint(Wnd, PS);
          try
            if DC <> 0 then Draw(DC);
          finally
            Windows.EndPaint(Wnd, PS);
          end;
          Msg.Result := 0;
          Exit;
        end
        else if (Msg.WParam <> 0) and ((FRole in [trPanel, trSlider, trTabs]) or CanThemeButton(FControl)) then
        begin
          if FRole = trPanel then
          begin
            if (TControl(FControl) is TGroupBox) and (Palette.OnAccent = clWhite) then
            begin
              FPrevious(Msg);
              Exit;
            end;
            // The LCL draws the OS tab pane over Color. Keep the notebook
            // header and child HWNDs, paint the page and its graphic controls.
            Page := TAccessWinControl(TControl(FControl));
            Windows.FillRect(HDC(Msg.WParam), Page.ClientRect, Page.Brush.Handle);
            if TControl(Page) is TGroupBox then
            begin
              // Native group titles ignore Font.Color on themed Windows.
              Saved := SaveDC(HDC(Msg.WParam));
              if Saved <> 0 then
              try
                Caption := UTF8Decode(FControl.Caption);
                R := Page.ClientRect;
                R.Left := Page.Scale96ToFont(2);
                SelectObject(HDC(Msg.WParam), Page.Font.Handle);
                SetBkMode(HDC(Msg.WParam), TRANSPARENT);
                SetTextColor(HDC(Msg.WParam), ColorToRGB(Palette.Text));
                Windows.DrawTextW(HDC(Msg.WParam), PWideChar(Caption), Length(Caption), R,
                  DT_SINGLELINE or DT_END_ELLIPSIS);
              finally
                RestoreDC(HDC(Msg.WParam), Saved);
              end;
            end;
            Page.PaintControls(HDC(Msg.WParam), nil);
            Msg.Result := 0;
            Exit;
          end;
          if FRole = trTabs then
          begin
            FPrevious(Msg);
            PaintThemeTabs(TWinControl(TControl(FControl)), HDC(Msg.WParam), Palette);
            Exit;
          end;
          if FRole = trSlider then
          begin
            // The common control may defer geometry changes until paint.
            FPrevious(Msg);
            Track := TTrackBar(TControl(FControl));
            if FLastPosition <> Track.Position then
            begin
              FLastPosition := Track.Position;
              // Wine can clip updates to just the old and new thumb.
              // Repaint the intervening rail once after a position change.
              Track.Invalidate;
            end;
          end;
          // On Win32 the LCL has already called BeginPaint for this DC.
          Draw(HDC(Msg.WParam));
          Msg.Result := 0;
          Exit;
        end;
    end;
  FPrevious(Msg);
end;

procedure Style(C: TControl; Capture: Boolean);
var
  I: Integer;
  Role: TThemeRole;
begin
  if C = nil then Exit;
  // TTabControl hosts a separate notebook outside the form component list.
  if (C is TTabControl) and (TTabControl(C).Tabs is TTabControlNoteBookStrings) then
    Style(TTabControlNoteBookStrings(TTabControl(C).Tabs).NoteBook, Capture);
  for I := 0 to C.ComponentCount - 1 do
    if C.Components[I] is TThemeBinding then
    begin
      if not Capture then TThemeBinding(C.Components[I]).Apply;
      Exit;
    end;
  if Capture and ((Current <> 0) or (Wine and (C is TTrackBar))) then
  begin
    Role := RoleFor(C);
    if Role <> trIgnore then TThemeBinding.Bind(C, Role);
  end;
end;

procedure ApplyAppTheme(Index: Integer);
var
  I, J: Integer;
  Form: TForm;
  Capture: Boolean;
begin
  if (Index < 0) or (Index >= ThemeCount) then Index := 0;
  Wine := GetProcAddress(GetModuleHandle('ntdll.dll'), 'wine_get_version') <> nil;
  if (Index = 0) and (Current = 0) and not Wine then Exit;
  Palette := GetThemeColors(Index);
  if Wine and (Index = 0) then
  begin
    // A native track may be white on white, even with classic styles.
    Palette.Border := clGrayText;
    Palette.Accent := clHighlight;
  end;
  Current := Index;
  // Capture before the first parent change propagates to its children.
  for Capture := True downto False do
    for I := 0 to Screen.FormCount - 1 do
    begin
      Form := Screen.Forms[I];
      if (Form.Owner <> Application) or Assigned(Form.OnPaint) or
         (csDestroying in Form.ComponentState) then Continue;
      Style(Form, Capture);
      for J := 0 to Form.ComponentCount - 1 do
        if Form.Components[J] is TControl then
          Style(TControl(Form.Components[J]), Capture);
    end;
end;

end.
