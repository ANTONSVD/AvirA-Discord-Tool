#include "Ui.hpp"
#include "Theme.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <initializer_list>
#include <cfloat>

namespace AvirA
{
	namespace Ui
	{
		static float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
		static ImU32 Alpha(ImU32 color, int a) { return (color & ~IM_COL32_A_MASK) | ((ImU32)a << IM_COL32_A_SHIFT); }
		static ImVec2 P(ImVec2 at, float x, float y) { return ImVec2(at.x + x, at.y + y); }

		void Icon(ImDrawList* d, int kind, ImVec2 p, float s, ImU32 c, float th)
		{
			float u = s / 16.0f;
			auto L = [&](float x1, float y1, float x2, float y2) { d->AddLine(P(p, x1 * u, y1 * u), P(p, x2 * u, y2 * u), c, th); };
			auto R = [&](float x1, float y1, float x2, float y2, float r) { d->AddRect(P(p, x1 * u, y1 * u), P(p, x2 * u, y2 * u), c, r * u, 0, th); };
			auto C = [&](float x, float y, float r) { d->AddCircle(P(p, x * u, y * u), r * u, c, 24, th); };
			auto F = [&](float x, float y, float r) { d->AddCircleFilled(P(p, x * u, y * u), r * u, c, 20); };
			auto Poly = [&](std::initializer_list<ImVec2> pts) { d->AddPolyline(pts.begin(), (int)pts.size(), c, 0, th); };
			switch (kind)
			{
			case IconGrid:
				R(1.5f, 1.5f, 7.0f, 7.0f, 1.2f); R(9.0f, 1.5f, 14.5f, 7.0f, 1.2f);
				R(1.5f, 9.0f, 7.0f, 14.5f, 1.2f); R(9.0f, 9.0f, 14.5f, 14.5f, 1.2f);
				break;
			case IconRadar:
				C(8, 8, 6.3f); C(8, 8, 2.2f); L(8, 8, 12.6f, 3.4f); F(8, 8, 1.2f);
				break;
			case IconCrosshair:
				C(8, 8, 5.4f); L(8, 1.4f, 8, 4.2f); L(8, 11.8f, 8, 14.6f); L(1.4f, 8, 4.2f, 8); L(11.8f, 8, 14.6f, 8); F(8, 8, 1.1f);
				break;
			case IconSend:
				Poly({ P(p, 14.5f * u, 1.5f * u), P(p, 1.5f * u, 8.0f * u), P(p, 7.2f * u, 9.3f * u), P(p, 14.5f * u, 1.5f * u), P(p, 7.2f * u, 9.3f * u), P(p, 7.8f * u, 14.5f * u) });
				break;
			case IconChat:
				R(1.5f, 2.0f, 14.5f, 12.0f, 2.0f); L(5.0f, 12.0f, 4.2f, 14.6f); L(4.2f, 14.6f, 8.2f, 12.0f); F(5.2f, 7.0f, 0.8f); F(8.0f, 7.0f, 0.8f); F(10.8f, 7.0f, 0.8f);
				break;
			case IconKeyboard:
				R(1.2f, 3.0f, 14.8f, 13.0f, 1.5f); F(4.0f, 6.0f, 0.7f); F(8.0f, 6.0f, 0.7f); F(12.0f, 6.0f, 0.7f); F(4.0f, 9.0f, 0.7f); F(8.0f, 9.0f, 0.7f); F(12.0f, 9.0f, 0.7f); L(4.4f, 11.2f, 11.6f, 11.2f);
				break;
			case IconWebhook:
				C(4.4f, 11.2f, 2.4f); C(11.6f, 4.8f, 2.4f); L(5.4f, 9.7f, 8.4f, 7.1f); L(8.0f, 10.4f, 10.7f, 7.8f);
				break;
			case IconBroom:
				L(11.2f, 1.4f, 7.0f, 8.6f); L(5.0f, 8.2f, 9.4f, 10.6f); L(3.2f, 13.6f, 6.4f, 8.6f); L(9.0f, 10.4f, 12.3f, 14.6f); L(7.4f, 8.5f, 3.4f, 11.4f);
				break;
			case IconShield:
				Poly({ P(p, 8.0f * u, 1.3f * u), P(p, 13.6f * u, 3.4f * u), P(p, 13.0f * u, 9.0f * u), P(p, 8.0f * u, 14.2f * u), P(p, 3.0f * u, 9.0f * u), P(p, 2.4f * u, 3.4f * u), P(p, 8.0f * u, 1.3f * u) }); L(5.3f, 7.7f, 7.2f, 9.6f); L(7.2f, 9.6f, 10.9f, 5.8f);
				break;
			case IconBolt:
				Poly({ P(p, 9.2f * u, 1.0f * u), P(p, 3.0f * u, 9.2f * u), P(p, 7.4f * u, 9.2f * u), P(p, 6.4f * u, 15.0f * u), P(p, 13.0f * u, 6.60f * u), P(p, 8.5f * u, 6.60f * u), P(p, 9.2f * u, 1.0f * u) });
				break;
			case IconVolume:
				Poly({ P(p, 2.0f * u, 6.0f * u), P(p, 5.0f * u, 6.0f * u), P(p, 9.0f * u, 2.2f * u), P(p, 9.0f * u, 13.8f * u), P(p, 5.0f * u, 10.0f * u), P(p, 2.0f * u, 10.0f * u) }); d->PathArcTo(P(p, 10.0f * u, 8.0f * u), 3.2f * u, -0.7f, 0.7f); d->PathStroke(c, 0, th); d->PathArcTo(P(p, 10.0f * u, 8.0f * u), 5.2f * u, -0.7f, 0.7f); d->PathStroke(c, 0, th);
				break;
			case IconServer:
				R(2.0f, 1.8f, 14.0f, 7.0f, 1.2f); R(2.0f, 9.0f, 14.0f, 14.2f, 1.2f); F(4.5f, 4.4f, 0.8f); F(4.5f, 11.6f, 0.8f); L(7.0f, 4.4f, 12.0f, 4.4f); L(7.0f, 11.6f, 12.0f, 11.6f);
				break;
			case IconSliders:
				L(1.5f, 3.6f, 14.5f, 3.6f); L(1.5f, 8.0f, 14.5f, 8.0f); L(1.5f, 12.4f, 14.5f, 12.4f); F(5.5f, 3.6f, 1.6f); F(10.5f, 8.0f, 1.6f); F(6.8f, 12.4f, 1.6f);
				break;
			case IconSearch:
				C(6.8f, 6.8f, 4.5f); L(10.2f, 10.2f, 14.7f, 14.7f);
				break;
			case IconPlus:
				L(8, 2.5f, 8, 13.5f); L(2.5f, 8, 13.5f, 8);
				break;
			case IconRefresh:
				d->PathArcTo(P(p, 8, 8), 5.4f * u, 0.35f, 5.4f); d->PathStroke(c, 0, th); d->AddTriangleFilled(P(p, 12.8f * u, 1.6f * u), P(p, 14.6f * u, 5.2f * u), P(p, 10.7f * u, 4.4f * u), c);
				break;
			case IconChevronDown:
				L(3.0f, 6.0f, 8.0f, 11.0f); L(8.0f, 11.0f, 13.0f, 6.0f);
				break;
			case IconChevronRight:
				L(6.0f, 3.0f, 11.0f, 8.0f); L(11.0f, 8.0f, 6.0f, 13.0f);
				break;
			case IconEye:
				d->PathArcTo(P(p, 8.0f * u, 8.0f * u), 7.0f * u, 3.45f, 5.98f); d->PathStroke(c, 0, th); d->PathArcTo(P(p, 8.0f * u, 8.0f * u), 7.0f * u, 0.30f, 2.84f); d->PathStroke(c, 0, th); C(8, 8, 2.0f);
				break;
			case IconEyeOff:
				d->PathArcTo(P(p, 8.0f * u, 8.0f * u), 7.0f * u, 3.45f, 5.98f); d->PathStroke(c, 0, th); d->PathArcTo(P(p, 8.0f * u, 8.0f * u), 7.0f * u, 0.30f, 2.84f); d->PathStroke(c, 0, th); L(2.2f, 2.2f, 13.8f, 13.8f);
				break;
			case IconX:
				L(3.2f, 3.2f, 12.8f, 12.8f); L(12.8f, 3.2f, 3.2f, 12.8f);
				break;
			case IconCheck:
				L(2.5f, 8.2f, 6.4f, 12.0f); L(6.4f, 12.0f, 13.6f, 4.2f);
				break;
			case IconCopy:
				R(5.0f, 5.0f, 13.5f, 13.5f, 1.2f); L(3.0f, 10.8f, 2.2f, 10.8f); L(2.2f, 10.8f, 2.2f, 2.2f); L(2.2f, 2.2f, 10.8f, 2.2f); L(10.8f, 2.2f, 10.8f, 3.0f);
				break;
			case IconKey:
				C(5.2f, 10.8f, 3.0f); L(7.4f, 8.6f, 14.0f, 2.0f); L(11.4f, 4.6f, 13.2f, 6.4f); L(9.8f, 6.2f, 11.6f, 8.0f);
				break;
			case IconInfo:
				C(8, 8, 6.4f); L(8, 7.0f, 8, 11.8f); F(8, 4.4f, 0.8f);
				break;
			case IconFilter:
				Poly({ P(p, 1.8f * u, 2.6f * u), P(p, 14.2f * u, 2.6f * u), P(p, 9.2f * u, 8.4f * u), P(p, 9.2f * u, 13.4f * u), P(p, 6.8f * u, 12.2f * u), P(p, 6.8f * u, 8.4f * u), P(p, 1.8f * u, 2.6f * u) });
				break;
			case IconPlay:
				d->AddTriangleFilled(P(p, 4.5f * u, 2.3f * u), P(p, 13.4f * u, 8.0f * u), P(p, 4.5f * u, 13.7f * u), c);
				break;
			case IconStop:
				d->AddRectFilled(P(p, 3.5f * u, 3.5f * u), P(p, 12.5f * u, 12.5f * u), c, 1.2f * u);
				break;
			case IconMic:
				R(6.0f, 1.4f, 10.0f, 9.4f, 2.0f); d->PathArcTo(P(p, 8.0f * u, 7.2f * u), 5.0f * u, 0.0f, 3.14f); d->PathStroke(c, 0, th); L(8.0f, 12.2f, 8.0f, 14.6f); L(5.4f, 14.6f, 10.6f, 14.6f);
				break;
			case IconDownload:
				L(8.0f, 1.6f, 8.0f, 10.0f); L(4.2f, 6.5f, 8.0f, 10.2f); L(8.0f, 10.2f, 11.8f, 6.5f); L(2.2f, 13.2f, 13.8f, 13.2f);
				break;
			case IconUpload:
				L(8.0f, 10.2f, 8.0f, 1.8f); L(4.2f, 5.4f, 8.0f, 1.7f); L(8.0f, 1.7f, 11.8f, 5.4f); L(2.2f, 13.2f, 13.8f, 13.2f);
				break;
			case IconClock:
				C(8, 8, 6.3f); L(8, 4.0f, 8, 8.2f); L(8, 8.2f, 11.0f, 9.8f);
				break;
			case IconUser:
				C(8, 5.2f, 3.0f); d->PathArcTo(P(p, 8.0f * u, 14.2f * u), 5.2f * u, 3.35f, 6.08f); d->PathStroke(c, 0, th);
				break;
			case IconTrash:
				L(2.4f, 4.0f, 13.6f, 4.0f); L(6.0f, 2.2f, 10.0f, 2.2f); L(3.8f, 4.0f, 4.6f, 14.0f); L(4.6f, 14.0f, 11.4f, 14.0f); L(11.4f, 14.0f, 12.2f, 4.0f); L(6.5f, 6.4f, 6.7f, 11.8f); L(9.5f, 6.4f, 9.3f, 11.8f);
				break;
			case IconExternal:
				L(8.0f, 8.0f, 14.0f, 2.0f); L(9.4f, 2.0f, 14.0f, 2.0f); L(14.0f, 2.0f, 14.0f, 6.6f); R(2.0f, 5.0f, 11.0f, 14.0f, 1.4f);
				break;
			case IconTerminal:
				R(1.5f, 2.0f, 14.5f, 14.0f, 1.5f); L(4.0f, 6.0f, 7.0f, 8.0f); L(7.0f, 8.0f, 4.0f, 10.0f); L(9.2f, 10.6f, 12.0f, 10.6f);
				break;
			case IconDots:
				F(3.4f, 8.0f, 1.15f); F(8.0f, 8.0f, 1.15f); F(12.6f, 8.0f, 1.15f);
				break;
			case IconArrowRight:
				L(2.0f, 8.0f, 13.6f, 8.0f); L(9.8f, 4.2f, 13.8f, 8.0f); L(13.8f, 8.0f, 9.8f, 11.8f);
				break;
			case IconWarning:
				Poly({ P(p, 8.0f * u, 1.8f * u), P(p, 14.5f * u, 13.6f * u), P(p, 1.5f * u, 13.6f * u), P(p, 8.0f * u, 1.8f * u) }); L(8.0f, 6.0f, 8.0f, 9.6f); F(8.0f, 11.5f, 0.7f);
				break;
			case IconSpark:
				L(8.0f, 1.4f, 8.0f, 4.4f); L(8.0f, 11.6f, 8.0f, 14.6f); L(1.4f, 8.0f, 4.4f, 8.0f); L(11.6f, 8.0f, 14.6f, 8.0f); L(3.8f, 3.8f, 5.8f, 5.8f); L(10.2f, 10.2f, 12.2f, 12.2f); L(12.2f, 3.8f, 10.2f, 5.8f); L(5.8f, 10.2f, 3.8f, 12.2f);
				break;
			}
		}

		bool Button(const char* label, float width, int kind, float height, bool disabled)
		{
			ImU32 bg = Panel2, hover = Panel3, active = Sidebar, border = LineStrong, text = Text2;
			if (kind == ButtonPrimary) { bg = Accent; hover = Accent2; active = Accent; border = Accent; text = AccentDark; }
			else if (kind == ButtonDanger) { bg = RedBg; hover = IM_COL32(48, 28, 31, 255); active = RedBg; border = IM_COL32(92, 50, 55, 255); text = Red; }
			else if (kind == ButtonQuiet) { bg = IM_COL32(0, 0, 0, 0); hover = Panel2; active = Panel3; border = IM_COL32(0, 0, 0, 0); text = Text3; }
			else if (kind == ButtonSubtle) { bg = Panel; hover = Panel2; active = Panel3; border = Line; text = Text2; }
			ImGui::PushStyleColor(ImGuiCol_Button, bg);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hover);
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, active);
			ImGui::PushStyleColor(ImGuiCol_Border, border);
			ImGui::PushStyleColor(ImGuiCol_Text, disabled ? Text3 : text);
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10, 0));
			if (width <= 0.0f) width = ImGui::CalcTextSize(label).x + 20.0f;
			if (disabled) ImGui::BeginDisabled();
			bool clicked = ImGui::Button(label, ImVec2(width, height));
			if (disabled) ImGui::EndDisabled();
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(5);
			return clicked && !disabled;
		}

		bool IconButton(const char* id, int icon, float size, float icon_size, const char* tip)
		{
			ImVec2 pos = ImGui::GetCursorScreenPos();
			ImGui::InvisibleButton(id, ImVec2(size, size));
			bool hovered = ImGui::IsItemHovered();
			bool clicked = ImGui::IsItemClicked();
			ImDrawList* d = ImGui::GetWindowDrawList();
			if (hovered) d->AddRectFilled(pos, ImVec2(pos.x + size, pos.y + size), Panel2, 4.0f);
			Icon(d, icon, ImVec2(pos.x + (size - icon_size) * 0.5f, pos.y + (size - icon_size) * 0.5f), icon_size, hovered ? Text : Text3);
			if (hovered && tip) Tooltip(tip);
			return clicked;
		}

		void Pill(const char* text, int kind)
		{
			ImU32 fg = Text2, bg = Panel2, border = Line;
			if (kind == PillGreen) { fg = Green; bg = GreenBg; border = IM_COL32(45, 72, 54, 255); }
			else if (kind == PillAmber) { fg = Accent2; bg = AccentBg; border = IM_COL32(83, 62, 32, 255); }
			else if (kind == PillRed) { fg = Red; bg = RedBg; border = IM_COL32(83, 45, 50, 255); }
			else if (kind == PillBlue) { fg = Blue; bg = BlueBg; border = IM_COL32(45, 57, 73, 255); }
			ImVec2 p = ImGui::GetCursorScreenPos();
			ImVec2 ts = ImGui::CalcTextSize(text);
			float h = ts.y + 4.0f;
			float w = ts.x + 13.0f;
			ImDrawList* d = ImGui::GetWindowDrawList();
			d->AddRectFilled(p, ImVec2(p.x + w, p.y + h), bg, 3.0f);
			d->AddRect(p, ImVec2(p.x + w, p.y + h), border, 3.0f);
			d->AddText(ImVec2(p.x + 6.5f, p.y + (h - ts.y) * 0.5f), fg, text);
			ImGui::Dummy(ImVec2(w, h));
		}

		void Dot(ImVec2 pos, ImU32 color, float radius)
		{
			ImDrawList* d = ImGui::GetWindowDrawList();
			d->AddCircleFilled(ImVec2(pos.x + radius + 1.0f, pos.y + radius + 1.0f), radius + 2.0f, Alpha(color, 18));
			d->AddCircleFilled(ImVec2(pos.x + radius + 1.0f, pos.y + radius + 1.0f), radius, color);
		}

		bool Switch(const char* id, bool* value)
		{
			ImVec2 pos = ImGui::GetCursorScreenPos();
			ImGui::InvisibleButton(id, ImVec2(28, 16));
			bool changed = false;
			if (ImGui::IsItemClicked()) { *value = !*value; changed = true; }
			bool hovered = ImGui::IsItemHovered();
			ImDrawList* d = ImGui::GetWindowDrawList();
			ImU32 off = hovered ? IM_COL32(48, 54, 63, 255) : IM_COL32(42, 47, 54, 255);
			d->AddRectFilled(pos, ImVec2(pos.x + 28, pos.y + 16), *value ? Accent : off, 8.0f);
			float kx = *value ? pos.x + 14.0f : pos.x + 2.0f;
			d->AddCircleFilled(ImVec2(kx + 6.0f, pos.y + 8.0f), 6.0f, *value ? AccentDark : IM_COL32(139, 146, 156, 255));
			return changed;
		}

		bool Check(const char* label, bool* value)
		{
			ImVec2 pos = ImGui::GetCursorScreenPos();
			ImVec2 ts = ImGui::CalcTextSize(label);
			float w = 13.0f + (label[0] ? 7.0f + ts.x : 0.0f);
			ImGui::InvisibleButton(label, ImVec2(w, 18));
			bool changed = false;
			if (ImGui::IsItemClicked()) { *value = !*value; changed = true; }
			bool hovered = ImGui::IsItemHovered();
			ImDrawList* d = ImGui::GetWindowDrawList();
			ImVec2 a = ImVec2(pos.x, pos.y + 2.0f);
			ImVec2 b = ImVec2(a.x + 13, a.y + 13);
			d->AddRectFilled(a, b, *value ? Accent : IM_COL32(15, 17, 20, 255), 3.0f);
			d->AddRect(a, b, *value ? Accent : (hovered ? IM_COL32(85, 93, 104, 255) : IM_COL32(61, 67, 75, 255)), 3.0f);
			if (*value) d->AddLine(ImVec2(a.x + 3, a.y + 6.6f), ImVec2(a.x + 5.4f, a.y + 9.2f), AccentDark, 1.6f), d->AddLine(ImVec2(a.x + 5.4f, a.y + 9.2f), ImVec2(a.x + 10.0f, a.y + 3.6f), AccentDark, 1.6f);
			if (label[0]) d->AddText(ImVec2(pos.x + 20, pos.y + 1.0f), hovered ? Text : Text2, label);
			return changed;
		}

		bool ToggleRow(const char* id, const char* title, const char* help, bool* value)
		{
			ImVec2 pos = ImGui::GetCursorScreenPos();
			float w = ImGui::GetContentRegionAvail().x;
			float h = help && help[0] ? 42.0f : 32.0f;
			ImGui::PushID(id);
			ImGui::InvisibleButton("row", ImVec2(w, h));
			bool changed = false;
			if (ImGui::IsItemClicked()) { *value = !*value; changed = true; }
			bool hovered = ImGui::IsItemHovered();
			ImDrawList* d = ImGui::GetWindowDrawList();
			if (hovered) d->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), IM_COL32(28, 31, 36, 110), 3.0f);
			d->AddText(ImVec2(pos.x, pos.y + 1.0f), Text, title);
			if (help && help[0]) d->AddText(ImVec2(pos.x, pos.y + 16.5f), Text3, help);
			ImVec2 sp = ImVec2(pos.x + w - 28, pos.y + (h - 16) * 0.5f);
			d->AddRectFilled(sp, ImVec2(sp.x + 28, sp.y + 16), *value ? Accent : IM_COL32(42, 47, 54, 255), 8.0f);
			d->AddCircleFilled(ImVec2((*value ? sp.x + 20 : sp.x + 8), sp.y + 8), 6.0f, *value ? AccentDark : IM_COL32(139, 146, 156, 255));
			d->AddLine(ImVec2(pos.x, pos.y + h - 1), ImVec2(pos.x + w, pos.y + h - 1), IM_COL32(38, 42, 48, 160), 1.0f);
			ImGui::PopID();
			ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + h));
			return changed;
		}

		void Label(const char* text)
		{
			if (g_font_small) ImGui::PushFont(g_font_small);
			ImGui::PushStyleColor(ImGuiCol_Text, Text3);
			ImGui::TextUnformatted(text);
			ImGui::PopStyleColor();
			if (g_font_small) ImGui::PopFont();
		}

		void Muted(const char* text)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, Text2);
			ImGui::TextUnformatted(text);
			ImGui::PopStyleColor();
		}

		void Tiny(const char* text)
		{
			if (g_font_small) ImGui::PushFont(g_font_small);
			ImGui::PushStyleColor(ImGuiCol_Text, Text3);
			ImGui::TextUnformatted(text);
			ImGui::PopStyleColor();
			if (g_font_small) ImGui::PopFont();
		}

		void Mono(const char* text, ImU32 color)
		{
			if (g_font_mono) ImGui::PushFont(g_font_mono);
			ImGui::PushStyleColor(ImGuiCol_Text, color);
			ImGui::TextUnformatted(text);
			ImGui::PopStyleColor();
			if (g_font_mono) ImGui::PopFont();
		}

		void MonoAt(ImVec2 pos, const char* text, ImU32 color)
		{
			ImDrawList* d = ImGui::GetWindowDrawList();
			ImFont* font = g_font_mono ? g_font_mono : ImGui::GetFont();
			d->AddText(font, font->LegacySize, pos, color, text);
		}

		bool TabBar(const char* id, const char* const* labels, int count, int* active)
		{
			ImGui::PushID(id);
			ImVec2 start = ImGui::GetCursorScreenPos();
			float x = start.x;
			float h = 34.0f;
			bool changed = false;
			ImDrawList* d = ImGui::GetWindowDrawList();
			for (int i = 0; i < count; i++)
			{
				ImVec2 ts = ImGui::CalcTextSize(labels[i]);
				float w = ts.x + 20.0f;
				ImGui::SetCursorScreenPos(ImVec2(x, start.y));
				ImGui::PushID(i);
				ImGui::InvisibleButton("tab", ImVec2(w, h));
				bool hovered = ImGui::IsItemHovered();
				if (ImGui::IsItemClicked() && *active != i) { *active = i; changed = true; }
				bool on = *active == i;
				d->AddText(ImVec2(x + 10.0f, start.y + (h - ts.y) * 0.5f), on ? Text : (hovered ? Text2 : Text3), labels[i]);
				if (on) d->AddRectFilled(ImVec2(x + 10.0f, start.y + h - 2.0f), ImVec2(x + w - 10.0f, start.y + h), Accent, 1.0f);
				ImGui::PopID();
				x += w;
			}
			d->AddLine(ImVec2(start.x, start.y + h), ImVec2(start.x + ImGui::GetContentRegionAvail().x, start.y + h), Line, 1.0f);
			ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + h + 12.0f));
			ImGui::PopID();
			return changed;
		}

		bool BeginCard(const char* id, float height, bool pad)
		{
			ImGui::PushStyleColor(ImGuiCol_ChildBg, Panel);
			ImGui::PushStyleColor(ImGuiCol_Border, Line);
			ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, pad ? ImVec2(13, 12) : ImVec2(0, 0));
			ImGuiChildFlags flags = ImGuiChildFlags_Borders;
			if (height <= 0.0f) flags |= ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysAutoResize;
			return ImGui::BeginChild(id, ImVec2(0, height), flags, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		}

		void EndCard()
		{
			ImGui::EndChild();
			ImGui::PopStyleVar(2);
			ImGui::PopStyleColor(2);
		}

		void CardHeader(const char* title, const char* desc)
		{
			ImVec2 p = ImGui::GetCursorScreenPos();
			float avail = ImGui::GetContentRegionAvail().x;
			ImDrawList* d = ImGui::GetWindowDrawList();
			d->AddText(ImVec2(p.x, p.y + 1.0f), Text, title);
			if (desc && desc[0])
			{
				ImVec2 ts = ImGui::CalcTextSize(title);
				float room = avail - ts.x - 10.0f;
				std::string text = desc;
				if (room < 18.0f) text.clear();
				else if (ImGui::CalcTextSize(text.c_str()).x > room)
				{
					while (!text.empty() && ImGui::CalcTextSize((text + "...").c_str()).x > room) text.pop_back();
					text += "...";
				}
				if (!text.empty()) d->AddText(ImVec2(p.x + ts.x + 8.0f, p.y + 2.0f), Text3, text.c_str());
			}
			d->AddLine(ImVec2(p.x, p.y + 29.0f), ImVec2(p.x + avail, p.y + 29.0f), Line, 1.0f);
			ImGui::Dummy(ImVec2(0, 40.0f));
		}

		void CardHeaderEnd() {}

		void Divider()
		{
			ImVec2 p = ImGui::GetCursorScreenPos();
			ImGui::GetWindowDrawList()->AddLine(p, ImVec2(p.x + ImGui::GetContentRegionAvail().x, p.y), Line, 1.0f);
			ImGui::Dummy(ImVec2(0, 1));
		}

		void Progress(float fraction, ImVec2 size)
		{
			ImVec2 p = ImGui::GetCursorScreenPos();
			ImDrawList* d = ImGui::GetWindowDrawList();
			d->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), IM_COL32(30, 34, 40, 255), size.y * 0.5f);
			d->AddRectFilled(p, ImVec2(p.x + size.x * Clamp01(fraction), p.y + size.y), Accent, size.y * 0.5f);
			ImGui::Dummy(size);
		}

		void FieldLabel(const char* text)
		{
			if (g_font_small) ImGui::PushFont(g_font_small);
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(133, 141, 151, 255));
			ImGui::TextUnformatted(text);
			ImGui::PopStyleColor();
			if (g_font_small) ImGui::PopFont();
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 2.0f);
		}

		void HelpText(const char* text)
		{
			if (g_font_small) ImGui::PushFont(g_font_small);
			ImGui::PushStyleColor(ImGuiCol_Text, Text3);
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextUnformatted(text);
			ImGui::PopTextWrapPos();
			ImGui::PopStyleColor();
			if (g_font_small) ImGui::PopFont();
		}

		void SeparatorText(const char* text)
		{
			if (g_font_small) ImGui::PushFont(g_font_small);
			ImGui::PushStyleColor(ImGuiCol_Text, Text3);
			ImGui::TextUnformatted(text);
			ImGui::PopStyleColor();
			if (g_font_small) ImGui::PopFont();
		}

		void IconText(int icon, const char* text, ImU32 color)
		{
			ImVec2 p = ImGui::GetCursorScreenPos();
			Icon(ImGui::GetWindowDrawList(), icon, ImVec2(p.x, p.y + 1.0f), 14.0f, color);
			ImGui::Dummy(ImVec2(18, 15));
			ImGui::SameLine(0, 0);
			ImGui::PushStyleColor(ImGuiCol_Text, color);
			ImGui::TextUnformatted(text);
			ImGui::PopStyleColor();
		}

		void Spinner(ImVec2 pos, float radius, ImU32 color)
		{
			float t = (float)((NowMillis() % 1000) / 1000.0);
			ImDrawList* d = ImGui::GetWindowDrawList();
			d->PathArcTo(ImVec2(pos.x + radius, pos.y + radius), radius - 1.0f, t * 6.283f, t * 6.283f + 4.4f);
			d->PathStroke(color, 0, 2.0f);
			ImGui::Dummy(ImVec2(radius * 2.0f, radius * 2.0f));
		}

		void Tooltip(const char* text)
		{
			ImGui::BeginTooltip();
			ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26.0f);
			ImGui::TextUnformatted(text);
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
		}

		bool InputText(const char* id, char* buffer, size_t size, const char* hint, float width, bool mono, bool read_only)
		{
			float field_width = width < 0.0f ? ImGui::GetContentRegionAvail().x : width;
			if (field_width > 0.0f) ImGui::PushItemWidth(field_width);
			ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(15, 17, 20, 255));
			ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(19, 22, 26, 255));
			ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(19, 22, 26, 255));
			ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(43, 48, 55, 255));
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(9, 6));
			if (mono && g_font_mono) ImGui::PushFont(g_font_mono);
			bool changed = ImGui::InputTextWithHint((std::string("##") + id).c_str(), hint, buffer, size, read_only ? ImGuiInputTextFlags_ReadOnly : 0);
			if (mono && g_font_mono) ImGui::PopFont();
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(4);
			if (field_width > 0.0f) ImGui::PopItemWidth();
			return changed;
		}

		bool Password(const char* id, char* buffer, size_t size, const char* hint, bool* visible, float width)
		{
			float w = width > 0.0f ? width : ImGui::GetContentRegionAvail().x;
			float eye = 28.0f;
			ImGui::BeginGroup();
			if (w > eye + 4.0f) ImGui::PushItemWidth(w - eye - 4.0f);
			ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(15, 17, 20, 255));
			ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(43, 48, 55, 255));
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(9, 6));
			ImGuiInputTextFlags flags = *visible ? 0 : ImGuiInputTextFlags_Password;
			bool changed = ImGui::InputTextWithHint((std::string("##") + id).c_str(), hint, buffer, size, flags);
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(2);
			if (w > eye + 4.0f) ImGui::PopItemWidth();
			ImGui::SameLine(0, 4);
			if (IconButton((std::string("##eye") + id).c_str(), *visible ? IconEyeOff : IconEye, eye, 14)) *visible = !*visible;
			ImGui::EndGroup();
			return changed;
		}

		bool Combo(const char* id, int* index, const char* const* items, int count, float width)
		{
			if (width > 0.0f) ImGui::PushItemWidth(width);
			ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(15, 17, 20, 255));
			ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(43, 48, 55, 255));
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(9, 6));
			const char* preview = (index && *index >= 0 && *index < count) ? items[*index] : "";
			bool changed = false;
			if (ImGui::BeginCombo((std::string("##") + id).c_str(), preview))
			{
				for (int i = 0; i < count; i++)
				{
					bool selected = *index == i;
					if (ImGui::Selectable(items[i], selected)) { *index = i; changed = true; }
					if (selected) ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(2);
			if (width > 0.0f) ImGui::PopItemWidth();
			return changed;
		}

		void KeyValue(const char* key, const char* value, bool mono_value)
		{
			ImVec2 p = ImGui::GetCursorScreenPos();
			float w = ImGui::GetContentRegionAvail().x;
			ImDrawList* d = ImGui::GetWindowDrawList();
			ImFont* right = mono_value && g_font_mono ? g_font_mono : ImGui::GetFont();
			ImVec2 ts = right->CalcTextSizeA(right->LegacySize, FLT_MAX, 0.0f, value);
			d->AddText(ImGui::GetFont(), ImGui::GetFontSize(), p, Text3, key);
			d->AddText(right, right->LegacySize, ImVec2(p.x + w - ts.x, p.y), Text2, value);
			ImGui::Dummy(ImVec2(0, 18));
		}

		void Empty(const char* title, const char* text)
		{
			ImGui::Dummy(ImVec2(0, 16));
			ImVec2 p = ImGui::GetCursorScreenPos();
			float w = ImGui::GetContentRegionAvail().x;
			Icon(ImGui::GetWindowDrawList(), IconSpark, ImVec2(p.x + w * 0.5f - 8, p.y), 16, Text3);
			ImGui::Dummy(ImVec2(0, 24));
			float tw = ImGui::CalcTextSize(title).x;
			ImGui::SetCursorScreenPos(ImVec2(p.x + (w - tw) * 0.5f, ImGui::GetCursorScreenPos().y));
			ImGui::TextUnformatted(title);
			if (text && text[0])
			{
				ImGui::PushStyleColor(ImGuiCol_Text, Text3);
				float sw = ImGui::CalcTextSize(text).x;
				if (sw > w) sw = w;
				ImGui::SetCursorScreenPos(ImVec2(p.x + (w - sw) * 0.5f, ImGui::GetCursorScreenPos().y));
				ImGui::TextUnformatted(text);
				ImGui::PopStyleColor();
			}
		}

		void Callout(const char* text, bool red)
		{
			float wrap = ImGui::GetContentRegionAvail().x - 22.0f;
			ImVec2 ts = ImGui::CalcTextSize(text, nullptr, false, wrap);
			ImGui::PushStyleColor(ImGuiCol_ChildBg, red ? ImVec4(0.149f, 0.090f, 0.098f, 1.0f) : ImVec4(0.145f, 0.112f, 0.075f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_Border, red ? ImVec4(0.361f, 0.173f, 0.188f, 1.0f) : ImVec4(0.360f, 0.270f, 0.150f, 1.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 9));
			ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
			static int counter = 0;
			ImGui::PushID(counter++);
			ImGui::BeginChild("##callout", ImVec2(0, ts.y + 18.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
			ImGui::PushStyleColor(ImGuiCol_Text, Text2);
			ImGui::TextWrapped("%s", text);
			ImGui::PopStyleColor();
			ImGui::EndChild();
			ImGui::PopID();
			ImGui::PopStyleVar(3);
			ImGui::PopStyleColor(2);
		}

		void Banner(const char* title, const char* text, bool red)
		{
			float wrap = ImGui::GetContentRegionAvail().x - 28.0f;
			ImVec2 ts = ImGui::CalcTextSize(text, nullptr, false, wrap);
			ImGui::PushStyleColor(ImGuiCol_ChildBg, red ? ImVec4(0.149f, 0.090f, 0.098f, 1.0f) : ImVec4(0.145f, 0.112f, 0.075f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_Border, red ? ImVec4(0.361f, 0.173f, 0.188f, 1.0f) : ImVec4(0.360f, 0.270f, 0.150f, 1.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(13, 10));
			ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 5.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
			static int counter = 0;
			ImGui::PushID(counter++);
			ImGui::BeginChild("##banner", ImVec2(0, ts.y + 40.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
			ImGui::PushStyleColor(ImGuiCol_Text, red ? Red : Accent);
			ImGui::TextUnformatted(title);
			ImGui::PopStyleColor();
			ImGui::PushStyleColor(ImGuiCol_Text, Text2);
			ImGui::TextWrapped("%s", text);
			ImGui::PopStyleColor();
			ImGui::EndChild();
			ImGui::PopID();
			ImGui::PopStyleVar(3);
			ImGui::PopStyleColor(2);
		}

		void ToolbarGap(float px) { ImGui::SameLine(0, px); }

		void PushTableStyle()
		{
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(10, 7));
			ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, IM_COL32(17, 19, 23, 255));
			ImGui::PushStyleColor(ImGuiCol_TableBorderLight, IM_COL32(38, 42, 48, 160));
			ImGui::PushStyleColor(ImGuiCol_TableRowBg, IM_COL32(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, IM_COL32(0, 0, 0, 0));
		}

		void PopTableStyle()
		{
			ImGui::PopStyleColor(4);
			ImGui::PopStyleVar();
		}
	}
}