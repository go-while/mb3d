unit ThemeButtons;

{$mode delphi}

interface

uses
  Windows, Graphics, Controls, ThemeColors;

function CanThemeButton(Control: TControl): Boolean;
procedure PaintThemeButton(Control: TControl; DC: HDC;
  const Colors: TThemeColors; Hot: Boolean);

implementation

uses
  Types, Math, StdCtrls, Buttons, LCLIntf;

type
  TSpeedAccess = class(TSpeedButton); // protected FState tracks a transient press
  TControlAccess = class(TControl);

function CanThemeButton(Control: TControl): Boolean;
var
  Style: LongInt;
begin
  Result := False;
  if (Control = nil) or ((Control.ClassType <> TButton) and
     (Control.ClassType <> TCheckBox) and (Control.ClassType <> TRadioButton) and
     (Control.ClassType <> TSpeedButton)) then Exit;
  if (Control.Color <> clDefault) and (Control.Color <> clBtnFace) and
     not TControlAccess(Control).ParentColor then Exit;
  if (Control.Font.Color <> clDefault) and (Control.Font.Color <> clWindowText)
     and (Control.Font.Color <> clBtnText) then Exit;
  if Control.ClassType = TSpeedButton then
    with TSpeedButton(Control) do
      Exit(not Flat and (Images = nil) and ((Glyph = nil) or Glyph.Empty));
  if TWinControl(Control).HandleAllocated then
  begin
    Style := Windows.GetWindowLong(TWinControl(Control).Handle, GWL_STYLE);
    if ((Style and (BS_ICON or BS_BITMAP or BS_PUSHLIKE)) <> 0) or
       ((Style and $F) = BS_OWNERDRAW) then Exit;
  end;
  Result := True;
end;

procedure PaintThemeButton(Control: TControl; DC: HDC;
  const Colors: TThemeColors; Hot: Boolean);
var
  Canvas: TCanvas;
  R, Box, Measure, Focus: TRect;
  Style, State, Cues, Flags, Saved, Size, X, Y, Gap: Integer;
  Wnd: HWND;
  Back, Ink, Face, Edge, Mark: TColor;
  Push, Radio, Down, Enabled, Checked, Focused, Toggled: Boolean;
  Caption: string;

  function Px(Value: Integer): Integer;
  begin
    Result := Control.Scale96ToFont(Value);
  end;

begin
  R := Control.ClientRect;
  if (R.Right <= 0) or (R.Bottom <= 0) then Exit;
  Enabled := Control.IsEnabled;
  Toggled := False;
  if Control.ClassType = TSpeedButton then
  begin
    Toggled := TSpeedButton(Control).Down;
    Style := BS_PUSHBUTTON;
    State := 0;
    if TSpeedAccess(Control).FState = bsDown then State := BST_PUSHED;
    Cues := 0;
    if Control.Parent <> nil then
      Cues := Windows.SendMessage(Control.Parent.Handle, WM_QUERYUISTATE, 0, 0);
    Focused := False;
  end
  else begin
    Wnd := TWinControl(Control).Handle;
    Style := Windows.GetWindowLong(Wnd, GWL_STYLE);
    State := Windows.SendMessage(Wnd, BM_GETSTATE, 0, 0);
    Cues := Windows.SendMessage(Wnd, WM_QUERYUISTATE, 0, 0);
    Focused := (Windows.GetFocus = Wnd) and ((Cues and UISF_HIDEFOCUS) = 0);
  end;
  Down := Enabled and ((State and BST_PUSHED) <> 0);
  Push := (Control.ClassType = TButton) or (Control.ClassType = TSpeedButton);
  Radio := Control.ClassType = TRadioButton;
  Checked := (State and (BST_CHECKED or BST_INDETERMINATE)) <> 0;
  Caption := TControlAccess(Control).Caption;

  Back := Colors.Surface;
  if (Control.Parent <> nil) and (Control.Parent.Color <> clDefault) and
     (Control.Parent.Color <> clBtnFace) then Back := Control.Parent.Color;
  Ink := Colors.Text;
  Edge := Colors.Border;
  if Push then Face := Colors.Panel else Face := Colors.Field;
  if Down or Toggled then Face := Colors.Pressed
  else if Enabled and Hot then Face := Colors.Hover;
  if not Enabled then Ink := Colors.Muted
  else if Hot or Down or Toggled or Focused or (Push and ((Style and $F) = BS_DEFPUSHBUTTON))
    then Edge := Colors.Accent;

  Saved := Windows.SaveDC(DC);
  if Saved = 0 then Exit;
  Canvas := nil;
  try
    Canvas := TCanvas.Create;
    Canvas.Handle := DC;
    Canvas.Brush.Color := Back;
    Canvas.FillRect(R);
    Focus := R;
    Flags := DT_LEFT;
    if Push then
    begin
      Canvas.Pen.Color := Edge;
      Canvas.Brush.Color := Face;
      if (Colors.OnAccent <> clWhite) and (R.Right > 4) and (R.Bottom > 4) then
      begin
        Canvas.Pen.Color := Colors.Field;
        if Hot or Focused then Canvas.Pen.Color := Colors.Accent;
        Canvas.Rectangle(R);
        Box := R;
        Types.InflateRect(Box, -1, -1);
        if Down or Toggled then Canvas.GradientFill(Box, Colors.Field, Face, gdVertical)
        else if Enabled then
          Canvas.GradientFill(Box, Face + $00161616, Face - $00080808, gdVertical);
      end
      else Canvas.RoundRect(0, 0, R.Right, R.Bottom, Px(6), Px(6));
      Windows.InflateRect(Focus, -Px(3), -Px(3));
      Flags := DT_CENTER;
      if Down then Windows.OffsetRect(R, Px(1), Px(1));
    end
    else begin
      Size := Min(Px(13), Min(R.Right, R.Bottom));
      Gap := Px(3);
      Y := (R.Bottom - Size) div 2;
      if (Style and BS_LEFTTEXT) <> 0 then
      begin
        X := R.Right - Size;
        R.Right := X - Gap;
      end
      else begin
        X := 0;
        R.Left := Size + Gap;
      end;
      if (Style and BS_CENTER) = BS_RIGHT then Flags := DT_RIGHT;
      Box := Rect(X, Y, X + Size, Y + Size);
      Mark := Colors.Accent;
      if not Enabled then Mark := Colors.Muted;
      if Checked then
      begin
        Edge := Mark;
        if Enabled and (Hot or Down) then Edge := Colors.Text;
        if not Radio then Face := Mark;
      end;
      Canvas.Brush.Color := Face;
      Canvas.Pen.Color := Edge;
      if Radio then Canvas.Ellipse(Box)
      else Canvas.RoundRect(Box.Left, Box.Top, Box.Right, Box.Bottom, Px(4), Px(4));
      if Checked and Radio then
      begin
        Windows.InflateRect(Box, -Size div 4, -Size div 4);
        Canvas.Brush.Color := Mark;
        Canvas.Ellipse(Box);
      end
      else if Checked then
      begin
        Canvas.Pen.Color := Colors.OnAccent;
        Canvas.Pen.Width := Max(1, Size div 6);
        if (State and BST_INDETERMINATE) <> 0 then
          Canvas.Line(X + Size div 4, Y + Size div 2, X + Size * 3 div 4, Y + Size div 2)
        else begin
          Canvas.MoveTo(X + Size div 5, Y + Size div 2);
          Canvas.LineTo(X + Size * 2 div 5, Y + Size * 3 div 4);
          Canvas.LineTo(X + Size * 4 div 5, Y + Size div 4);
        end;
      end;
    end;

    if (Caption <> '') and (R.Right > R.Left) then
    begin
      Windows.SelectObject(DC, Control.Font.Handle);
      Windows.SetBkMode(DC, TRANSPARENT);
      Windows.SetTextColor(DC, ColorToRGB(Ink));
      if (Cues and UISF_HIDEACCEL) <> 0 then Flags := Flags or DT_HIDEPREFIX;
      if (Style and BS_MULTILINE) <> 0 then
      begin
        Flags := Flags or DT_WORDBREAK;
        Measure := R;
        LCLIntf.DrawText(DC, PChar(Caption), Length(Caption), Measure, Flags or DT_CALCRECT);
        Inc(R.Top, Max(0, (R.Bottom - Measure.Bottom) div 2));
      end
      else Flags := Flags or DT_SINGLELINE or DT_VCENTER;
      LCLIntf.DrawText(DC, PChar(Caption), Length(Caption), R, Flags);
    end;
    if Focused then Windows.DrawFocusRect(DC, Focus);
  finally
    if Canvas <> nil then Canvas.Handle := 0;
    Canvas.Free;
    Windows.RestoreDC(DC, Saved);
  end;
end;

end.
