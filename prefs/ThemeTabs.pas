unit ThemeTabs;

{$mode delphi}

interface

uses
  Windows, Controls, ThemeColors;

procedure PaintThemeTabs(Control: TWinControl; DC: HDC; const Colors: TThemeColors);

implementation

uses
  Types, Graphics, CommCtrl;

procedure PaintThemeTabs(Control: TWinControl; DC: HDC; const Colors: TThemeColors);
const
  DCBrush = 18; // Win32 DC_BRUSH
var
  Wnd: HWND;
  Item: TCITEMW;
  Caption: array[0..255] of WideChar;
  Client, Page, Header, R, Bar: TRect;
  I, Count, Selected, Focus, Saved, Flags, Cues: Integer;

  procedure Fill(const Bounds: TRect; Color: TColor);
  begin
    SetDCBrushColor(DC, ColorToRGB(Color));
    Windows.FillRect(DC, Bounds, GetStockObject(DCBrush));
  end;

begin
  // Hook TPageControl or the inner notebook of an LCL TTabControl.
  Wnd := Control.Handle;
  if (GetWindowLong(Wnd, GWL_STYLE) and
      (TCS_OWNERDRAWFIXED or TCS_VERTICAL or TCS_BOTTOM or TCS_MULTISELECT)) <> 0 then Exit;
  if SendMessage(Wnd, TCM_GETIMAGELIST, 0, 0) <> 0 then Exit;
  Count := SendMessage(Wnd, TCM_GETITEMCOUNT, 0, 0);
  if Count <= 0 then Exit;
  Selected := SendMessage(Wnd, TCM_GETCURSEL, 0, 0);
  Cues := SendMessage(Wnd, WM_QUERYUISTATE, 0, 0);
  Focus := -1;
  if (GetFocus = Wnd) and ((Cues and UISF_HIDEFOCUS) = 0) then
    Focus := SendMessage(Wnd, TCM_GETCURFOCUS, 0, 0);

  // LCL moves the LM_PAINT origin to the page. Tab rectangles are native.
  Windows.GetClientRect(Wnd, Client);
  Page := Client;
  SendMessage(Wnd, TCM_ADJUSTRECT, 0, LPARAM(@Page));
  Header := Rect(-Page.Left, -Page.Top, Client.Right - Page.Left, 0);
  Saved := SaveDC(DC);
  if Saved = 0 then Exit;
  try
    IntersectClipRect(DC, Header.Left, Header.Top, Header.Right, Header.Bottom);
    SelectObject(DC, GetStockObject(DCBrush));
    Fill(Header, Colors.Surface);
    SelectObject(DC, Control.Font.Handle);
    SetBkMode(DC, TRANSPARENT);
    if Control.IsEnabled then SetTextColor(DC, ColorToRGB(Colors.Text))
    else SetTextColor(DC, ColorToRGB(Colors.Muted));
    Flags := DT_CENTER or DT_VCENTER or DT_SINGLELINE;
    if (Cues and UISF_HIDEACCEL) <> 0 then Flags := Flags or DT_HIDEPREFIX;
    Item := Default(TCITEMW);
    Item.mask := TCIF_TEXT;
    Item.cchTextMax := Length(Caption);
    for I := 0 to Count - 1 do
    begin
      if SendMessage(Wnd, TCM_GETITEMRECT, I, LPARAM(@R)) = 0 then Continue;
      Item.pszText := @Caption[0];
      if SendMessage(Wnd, TCM_GETITEMW, I, LPARAM(@Item)) = 0 then Continue;
      Windows.OffsetRect(R, -Page.Left, -Page.Top);
      if I = Selected then
      begin
        Fill(R, Colors.Panel);
        Bar := R;
        Bar.Top := Bar.Bottom - Control.Scale96ToFont(2);
        Fill(Bar, Colors.Accent);
      end;
      Windows.DrawTextW(DC, Item.pszText, -1, R, Flags);
      if I = Focus then Windows.DrawFocusRect(DC, R);
    end;
  finally
    RestoreDC(DC, Saved);
  end;
end;

end.
