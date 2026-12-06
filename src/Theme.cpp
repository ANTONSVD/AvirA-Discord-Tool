#include "Theme.hpp"
#include "imgui.h"

namespace AvirA
{
	ImFont* g_font_title = nullptr;
	ImFont* g_font_section = nullptr;
	ImFont* g_font_small = nullptr;
	ImFont* g_font_mono = nullptr;
	ImTextureID g_logo_texture = 0;

	float C_Theme::m_accent_r = 0.878f;
	float C_Theme::m_accent_g = 0.627f;
	float C_Theme::m_accent_b = 0.294f;

	static ImVec4 C(float r, float g, float b, float a = 1.0f)
	{
		return ImVec4(r, g, b, a);
	}

	void C_Theme::Apply()
	{
		ImGuiStyle& style = ImGui::GetStyle();
		style.WindowRounding = 6.0f;
		style.ChildRounding = 5.0f;
		style.FrameRounding = 4.0f;
		style.GrabRounding = 4.0f;
		style.PopupRounding = 6.0f;
		style.ScrollbarRounding = 4.0f;
		style.TabRounding = 4.0f;
		style.WindowBorderSize = 0.0f;
		style.ChildBorderSize = 1.0f;
		style.FrameBorderSize = 1.0f;
		style.WindowPadding = ImVec2(0, 0);
		style.FramePadding = ImVec2(9, 6);
		style.ItemSpacing = ImVec2(8, 7);
		style.ItemInnerSpacing = ImVec2(6, 4);
		style.ScrollbarSize = 8.0f;
		style.GrabMinSize = 10.0f;
		style.CellPadding = ImVec2(10, 7);
		ImVec4* colors = style.Colors;
		colors[ImGuiCol_Text] = C(0.902f, 0.910f, 0.922f);
		colors[ImGuiCol_TextDisabled] = C(0.435f, 0.463f, 0.502f);
		colors[ImGuiCol_WindowBg] = C(0.047f, 0.051f, 0.059f);
		colors[ImGuiCol_ChildBg] = C(0.078f, 0.086f, 0.102f);
		colors[ImGuiCol_PopupBg] = C(0.086f, 0.094f, 0.110f, 1.0f);
		colors[ImGuiCol_Border] = C(0.149f, 0.165f, 0.188f);
		colors[ImGuiCol_BorderShadow] = C(0, 0, 0, 0);
		colors[ImGuiCol_FrameBg] = C(0.059f, 0.067f, 0.078f);
		colors[ImGuiCol_FrameBgHovered] = C(0.075f, 0.086f, 0.102f);
		colors[ImGuiCol_FrameBgActive] = C(0.075f, 0.086f, 0.102f);
		colors[ImGuiCol_TitleBg] = C(0.059f, 0.063f, 0.075f);
		colors[ImGuiCol_TitleBgActive] = C(0.059f, 0.063f, 0.075f);
		colors[ImGuiCol_TitleBgCollapsed] = C(0.059f, 0.063f, 0.075f);
		colors[ImGuiCol_MenuBarBg] = C(0.059f, 0.063f, 0.075f);
		colors[ImGuiCol_ScrollbarBg] = C(0, 0, 0, 0);
		colors[ImGuiCol_ScrollbarGrab] = C(0.169f, 0.188f, 0.216f);
		colors[ImGuiCol_ScrollbarGrabHovered] = C(0.227f, 0.251f, 0.286f);
		colors[ImGuiCol_ScrollbarGrabActive] = C(0.310f, 0.341f, 0.376f);
		colors[ImGuiCol_CheckMark] = C(m_accent_r, m_accent_g, m_accent_b);
		colors[ImGuiCol_SliderGrab] = C(m_accent_r, m_accent_g, m_accent_b);
		colors[ImGuiCol_SliderGrabActive] = C(0.941f, 0.714f, 0.392f);
		colors[ImGuiCol_Button] = C(0.102f, 0.114f, 0.133f);
		colors[ImGuiCol_ButtonHovered] = C(0.125f, 0.141f, 0.165f);
		colors[ImGuiCol_ButtonActive] = C(0.110f, 0.122f, 0.141f);
		colors[ImGuiCol_Header] = C(0.106f, 0.118f, 0.137f);
		colors[ImGuiCol_HeaderHovered] = C(0.125f, 0.141f, 0.165f);
		colors[ImGuiCol_HeaderActive] = C(0.110f, 0.122f, 0.141f);
		colors[ImGuiCol_Tab] = C(0.106f, 0.118f, 0.137f);
		colors[ImGuiCol_TabHovered] = C(0.125f, 0.141f, 0.165f);
		colors[ImGuiCol_TabActive] = C(0.106f, 0.118f, 0.137f);
		colors[ImGuiCol_TabUnfocused] = C(0.106f, 0.118f, 0.137f);
		colors[ImGuiCol_TabUnfocusedActive] = C(0.106f, 0.118f, 0.137f);
		colors[ImGuiCol_Separator] = C(0.149f, 0.165f, 0.188f);
		colors[ImGuiCol_SeparatorHovered] = C(m_accent_r, m_accent_g, m_accent_b, 0.6f);
		colors[ImGuiCol_SeparatorActive] = C(m_accent_r, m_accent_g, m_accent_b);
		colors[ImGuiCol_PlotHistogram] = C(m_accent_r, m_accent_g, m_accent_b);
		colors[ImGuiCol_NavHighlight] = C(m_accent_r, m_accent_g, m_accent_b, 0.6f);
		colors[ImGuiCol_TableHeaderBg] = C(0.067f, 0.075f, 0.090f);
		colors[ImGuiCol_TableBorderLight] = C(0.149f, 0.165f, 0.188f, 0.7f);
	}

	unsigned C_Theme::AccentU32(float alpha)
	{
		return ImGui::GetColorU32(ImVec4(m_accent_r, m_accent_g, m_accent_b, alpha));
	}

	ImVec2 C_Theme::AccentVec(float alpha)
	{
		return ImVec2(m_accent_r, m_accent_g);
	}

	void C_Theme::Spinner(const char* id, float size, float thickness)
	{
		ImVec2 pos = ImGui::GetCursorScreenPos();
		ImVec2 center = ImVec2(pos.x + size * 0.5f, pos.y + size * 0.5f);
		float time = (float)ImGui::GetTime() * 3.2f;
		int segments = 14;
		float radius = size * 0.5f - thickness;
		ImDrawList* list = ImGui::GetWindowDrawList();
		for (int i = 0; i < segments; i++)
		{
			float a0 = time + (float)i * (6.28318f / (float)segments);
			float a1 = time + (float)(i + 1) * (6.28318f / (float)segments);
			float fade = (float)i / (float)segments;
			ImU32 part = ImGui::GetColorU32(ImVec4(m_accent_r, m_accent_g, m_accent_b, 0.15f + 0.75f * fade));
			ImVec2 p0 = ImVec2(center.x + cosf(a0) * radius, center.y + sinf(a0) * radius);
			ImVec2 p1 = ImVec2(center.x + cosf(a1) * radius, center.y + sinf(a1) * radius);
			list->AddLine(p0, p1, part, thickness);
		}
		ImGui::Dummy(ImVec2(size, size));
		(void)id;
	}

	bool C_Theme::FadedButton(const char* id, const char* label, bool active, float width)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, active ? ImVec4(1, 1, 1, 1) : ImVec4(0.62f, 0.64f, 0.72f, 1));
		ImGui::PushStyleColor(ImGuiCol_Button, active ? ImVec4(m_accent_r, m_accent_g, m_accent_b, 0.92f) : ImVec4(0.115f, 0.122f, 0.155f, 1));
		bool pressed = false;
		std::string full = std::string(label) + id;
		if (width > 0)
			pressed = ImGui::Button(full.c_str(), ImVec2(width, 0));
		else
			pressed = ImGui::Button(full.c_str());
		ImGui::PopStyleColor(2);
		return pressed;
	}

	float C_Theme::Pulse(u64 millis, float speed)
	{
		float t = (float)(millis % 2000) / 2000.0f;
		return 0.55f + 0.45f * sinf(t * 6.28318f * speed);
	}

	unsigned C_Theme::BarColor(float fraction)
	{
		if (fraction < 0.0f)
			fraction = 0.0f;
		if (fraction > 1.0f)
			fraction = 1.0f;
		return ImGui::GetColorU32(ImVec4(m_accent_r * fraction + 0.25f * (1.0f - fraction), m_accent_g * fraction + 0.25f * (1.0f - fraction), m_accent_b * fraction + 0.3f * (1.0f - fraction), 1.0f));
	}

	void C_Theme::PageTitle(const char* title, const char* subtitle)
	{
		ImGui::BeginGroup();
		if (g_font_title)
			ImGui::PushFont(g_font_title);
		ImGui::TextUnformatted(title);
		if (g_font_title)
			ImGui::PopFont();
		if (subtitle && subtitle[0])
		{
			if (g_font_small)
				ImGui::PushFont(g_font_small);
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.52f, 0.54f, 0.63f, 1));
			ImGui::TextUnformatted(subtitle);
			ImGui::PopStyleColor();
			if (g_font_small)
				ImGui::PopFont();
		}
		ImGui::EndGroup();
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImVec2 bar_pos = ImGui::GetCursorScreenPos();
		list->AddRectFilled(ImVec2(bar_pos.x, bar_pos.y + 2.0f), ImVec2(bar_pos.x + 30.0f, bar_pos.y + 5.0f), AccentU32(0.9f), 2.0f);
		ImGui::Dummy(ImVec2(0, 10));
	}

	void C_Theme::SectionHeader(const char* title, const char* subtitle)
	{
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImVec2 pos = ImGui::GetCursorScreenPos();
		float x = pos.x;
		float y = pos.y + 8.0f;
		list->AddCircleFilled(ImVec2(x + 4, y - 2), 3.5f, AccentU32(1.0f));
		ImGui::Dummy(ImVec2(14, 0));
		ImGui::SameLine(0, 0);
		if (g_font_title)
			ImGui::PushFont(g_font_title);
		ImGui::TextUnformatted(title);
		if (g_font_title)
			ImGui::PopFont();
		if (subtitle && subtitle[0])
		{
			ImGui::SameLine();
			if (g_font_small)
				ImGui::PushFont(g_font_small);
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.50f, 0.52f, 0.61f, 1));
			ImGui::TextUnformatted(subtitle);
			ImGui::PopStyleColor();
			if (g_font_small)
				ImGui::PopFont();
		}
	}

	void C_Theme::Help(const char* tip)
	{
		if (!tip || !tip[0])
			return;
		ImGui::SameLine(0, 6);
		ImVec2 pos = ImGui::GetCursorScreenPos();
		float size = 16.0f;
		ImGui::InvisibleButton(("##help" + std::string(tip)).c_str(), ImVec2(size, size));
		bool hovered = ImGui::IsItemHovered();
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImU32 ring = hovered ? AccentU32(1.0f) : ImGui::GetColorU32(ImVec4(0.42f, 0.44f, 0.53f, 1));
		list->AddCircle(ImVec2(pos.x + size * 0.5f, pos.y + size * 0.5f), size * 0.5f - 1.0f, ring, 20, 1.4f);
		if (g_font_small)
			ImGui::PushFont(g_font_small);
		ImVec2 text_size = ImGui::CalcTextSize("?");
		list->AddText(ImVec2(pos.x + (size - text_size.x) * 0.5f, pos.y + (size - text_size.y) * 0.5f), ring, "?");
		if (g_font_small)
			ImGui::PopFont();
		if (hovered)
		{
			ImGui::BeginTooltip();
			ImGui::PushTextWrapPos(ImGui::GetFontSize() * 22.0f);
			ImGui::TextUnformatted(tip);
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
		}
	}

	bool C_Theme::Switch(const char* id, bool* value)
	{
		ImVec2 pos = ImGui::GetCursorScreenPos();
		float width = 36.0f;
		float height = 20.0f;
		bool changed = false;
		ImGui::InvisibleButton(id, ImVec2(width, height));
		if (ImGui::IsItemClicked())
		{
			*value = !*value;
			changed = true;
		}
		bool hovered = ImGui::IsItemHovered();
		ImDrawList* list = ImGui::GetWindowDrawList();
		float t = *value ? 1.0f : 0.0f;
		ImU32 bg = *value ? AccentU32(0.92f) : ImGui::GetColorU32(ImVec4(hovered ? 0.24f : 0.18f, hovered ? 0.25f : 0.19f, hovered ? 0.32f : 0.25f, 1));
		list->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), bg, height * 0.5f);
		float knob_x = pos.x + 2.0f + t * (width - height);
		list->AddCircleFilled(ImVec2(knob_x + height * 0.5f - 2.0f, pos.y + height * 0.5f), height * 0.5f - 3.0f, ImGui::GetColorU32(ImVec4(0.97f, 0.98f, 1.0f, 1)));
		return changed;
	}

	bool C_Theme::Toggle(const char* label, bool* value)
	{
		ImGui::PushID(label);
		bool changed = Switch("##sw", value);
		ImGui::SameLine(0, 8);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(label);
		ImGui::PopID();
		return changed;
	}

	bool C_Theme::NavItem(const char* id, const char* icon, const char* label, const char* badge, bool active, int indent)
	{
		ImVec2 pos = ImGui::GetCursorScreenPos();
		float width = ImGui::GetContentRegionAvail().x;
		float height = 34.0f;
		ImGui::InvisibleButton(id, ImVec2(width, height));
		bool hovered = ImGui::IsItemHovered();
		bool clicked = ImGui::IsItemClicked();
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImVec2 a = pos;
		ImVec2 b = ImVec2(pos.x + width, pos.y + height);
		if (active)
			list->AddRectFilled(a, b, ImGui::GetColorU32(ImVec4(0.125f, 0.135f, 0.175f, 1)), 9.0f);
		else if (hovered)
			list->AddRectFilled(a, b, ImGui::GetColorU32(ImVec4(0.10f, 0.108f, 0.14f, 1)), 9.0f);
		if (active)
			list->AddRectFilled(ImVec2(a.x + 3, a.y + 9), ImVec2(a.x + 6, b.y - 9), AccentU32(1.0f), 2.0f);
		ImVec4 icon_color = active ? ImVec4(m_accent_r, m_accent_g, m_accent_b, 1) : ImVec4(0.45f, 0.47f, 0.56f, 1);
		if (icon && icon[0])
			list->AddText(ImVec2(a.x + 14.0f + indent, a.y + (height - ImGui::GetFontSize()) * 0.5f), ImGui::GetColorU32(icon_color), icon);
		ImVec4 text_color = active ? ImVec4(0.97f, 0.97f, 1.0f, 1.0f) : ImVec4(0.60f, 0.62f, 0.71f, hovered ? 1.0f : 0.92f);
		list->AddText(ImVec2(a.x + 38.0f + indent, a.y + (height - ImGui::GetFontSize()) * 0.5f), ImGui::GetColorU32(text_color), label);
		if (badge && badge[0])
		{
			ImVec2 ts = ImGui::CalcTextSize(badge);
			ImVec2 chip_a = ImVec2(b.x - ts.x - 20.0f, a.y + 9.0f);
			ImVec2 chip_b = ImVec2(b.x - 8.0f, b.y - 9.0f);
			list->AddRectFilled(chip_a, chip_b, ImGui::GetColorU32(ImVec4(0.16f, 0.17f, 0.22f, 1)), 8.0f);
			list->AddCircleFilled(ImVec2(chip_a.x + 7.0f, (chip_a.y + chip_b.y) * 0.5f), 2.2f, ImGui::GetColorU32(ImVec4(0.45f, 0.9f, 0.55f, 1)));
			list->AddText(ImVec2(chip_a.x + 12.0f, chip_a.y + 1.0f), ImGui::GetColorU32(ImVec4(0.62f, 0.65f, 0.73f, 1)), badge);
		}
		return clicked;
	}

	bool C_Theme::PrimaryButton(const char* label, const ImVec2& size)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(m_accent_r, m_accent_g, m_accent_b, 0.94f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(m_accent_r + 0.06f, m_accent_g + 0.06f, m_accent_b + 0.06f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(m_accent_r - 0.05f, m_accent_g - 0.05f, m_accent_b - 0.05f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
		bool pressed = size.x > 0 ? ImGui::Button(label, size) : ImGui::Button(label);
		ImGui::PopStyleColor(4);
		return pressed;
	}

	void C_Theme::Chip(const char* text, float r, float g, float b)
	{
		ImVec2 ts = ImGui::CalcTextSize(text);
		ImVec2 pos = ImGui::GetCursorScreenPos();
		float height = ts.y + 6.0f;
		ImDrawList* list = ImGui::GetWindowDrawList();
		list->AddRectFilled(pos, ImVec2(pos.x + ts.x + 16.0f, pos.y + height), ImGui::GetColorU32(ImVec4(r, g, b, 0.16f)), height * 0.5f);
		list->AddRect(pos, ImVec2(pos.x + ts.x + 16.0f, pos.y + height), ImGui::GetColorU32(ImVec4(r, g, b, 0.35f)), height * 0.5f);
		list->AddText(ImVec2(pos.x + 8.0f, pos.y + 3.0f), ImGui::GetColorU32(ImVec4(r, g, b, 1.0f)), text);
		ImGui::Dummy(ImVec2(ts.x + 16.0f, height));
	}

	void C_Theme::ChipAccent(const char* text)
	{
		Chip(text, m_accent_r, m_accent_g, m_accent_b);
	}

	void C_Theme::Divider()
	{
		ImGui::Dummy(ImVec2(0, 2));
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImVec2 pos = ImGui::GetCursorScreenPos();
		float width = ImGui::GetContentRegionAvail().x;
		list->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + 1.0f), ImGui::GetColorU32(ImVec4(0.15f, 0.16f, 0.20f, 1)), 1.0f);
		ImGui::Dummy(ImVec2(0, 5));
	}

	void C_Theme::Card(const char* id, float height, const char* title, const char* tip, const char* subtitle)
	{
		ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.085f, 0.080f, 0.118f, 1.0f));
		ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1, 1, 1, 0.10f));
		ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 13));
		ImGui::BeginChild(id, ImVec2(0, height), true);
		if (title)
		{
			ImGui::BeginGroup();
			if (g_font_title)
				ImGui::PushFont(g_font_title);
			ImGui::TextUnformatted(title);
			if (g_font_title)
				ImGui::PopFont();
			ImGui::EndGroup();
			Help(tip);
			if (subtitle && subtitle[0])
			{
				ImGui::SameLine(0, 10);
				if (g_font_small)
					ImGui::PushFont(g_font_small);
				ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.50f, 0.52f, 0.61f, 1));
				ImGui::TextUnformatted(subtitle);
				ImGui::PopStyleColor();
				if (g_font_small)
					ImGui::PopFont();
			}
			ImGui::Dummy(ImVec2(0, 2));
		}
	}

	void C_Theme::CardEnd()
	{
		ImGui::EndChild();
		ImGui::PopStyleVar(2);
		ImGui::PopStyleColor(2);
	}


	bool C_Theme::Check(const char* label, bool* value)
	{
		ImGui::PushID(label);
		float size = 18.0f;
		ImVec2 pos = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##ck", ImVec2(size, size));
		bool changed = false;
		if (ImGui::IsItemClicked())
		{
			*value = !*value;
			changed = true;
		}
		bool hovered = ImGui::IsItemHovered();
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImVec2 center = ImVec2(pos.x + size * 0.5f, pos.y + size * 0.5f);
		if (*value)
			list->AddCircleFilled(center, size * 0.5f - 1.0f, AccentU32(0.95f), 18);
		else
			list->AddCircle(center, size * 0.5f - 1.5f, ImGui::GetColorU32(ImVec4(hovered ? 0.55f : 0.35f, hovered ? 0.57f : 0.37f, hovered ? 0.66f : 0.44f, 1)), 18, 1.6f);
		if (*value)
		{
			ImU32 tick = ImGui::GetColorU32(ImVec4(1, 1, 1, 1));
			list->AddLine(ImVec2(center.x - 4.0f, center.y + 0.5f), ImVec2(center.x - 1.0f, center.y + 3.5f), tick, 1.8f);
			list->AddLine(ImVec2(center.x - 1.0f, center.y + 3.5f), ImVec2(center.x + 4.5f, center.y - 3.5f), tick, 1.8f);
		}
		const char* shown = label;
		std::string text_holder;
		const char* id_mark = strstr(label, "##");
		if (id_mark)
		{
			text_holder.assign(label, id_mark - label);
			shown = text_holder.c_str();
		}
		ImGui::SameLine(0, 8);
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (size - ImGui::GetFontSize()) * 0.5f);
		ImGui::TextUnformatted(shown);
		ImGui::PopID();
		return changed;
	}

	bool C_Theme::SliderInt(const char* label, int* value, int min, int max)
	{
		if (max <= min)
			max = min + 1;
		ImGui::PushID(label);
		std::string label_text(label);
		const char* id_mark = strstr(label, "##");
		if (id_mark)
			label_text.assign(label, id_mark - label);
		float total = ImGui::CalcItemWidth();
		float label_w = ImGui::CalcTextSize(label_text.c_str()).x;
		float track_w = total - label_w - 12.0f;
		if (track_w < 40.0f)
			track_w = 40.0f;
		float height = ImGui::GetFrameHeight();
		ImVec2 pos = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##sl", ImVec2(track_w, height));
		bool changed = false;
		if (ImGui::IsItemActive())
		{
			float mx = ImGui::GetIO().MousePos.x;
			float f = (mx - pos.x) / track_w;
			if (f < 0.0f)
				f = 0.0f;
			if (f > 1.0f)
				f = 1.0f;
			int next = min + (int)(f * (float)(max - min) + 0.5f);
			if (next != *value)
			{
				*value = next;
				changed = true;
			}
		}
		float f = (float)(*value - min) / (float)(max - min);
		if (f < 0.0f)
			f = 0.0f;
		if (f > 1.0f)
			f = 1.0f;
		bool hovered = ImGui::IsItemHovered() || ImGui::IsItemActive();
		ImDrawList* list = ImGui::GetWindowDrawList();
		float cy = pos.y + height * 0.5f;
		ImVec2 a = ImVec2(pos.x, cy - 2.0f);
		ImVec2 b = ImVec2(pos.x + track_w, cy + 2.0f);
		list->AddRectFilled(a, b, ImGui::GetColorU32(ImVec4(0.14f, 0.15f, 0.19f, 1)), 2.0f);
		ImVec2 fill_end = ImVec2(pos.x + track_w * f, cy + 2.0f);
		list->AddRectFilled(a, fill_end, AccentU32(0.85f), 2.0f);
		float knob_x = pos.x + track_w * f;
		list->AddCircleFilled(ImVec2(knob_x, cy), hovered ? 7.5f : 6.5f, ImGui::GetColorU32(ImVec4(0.96f, 0.97f, 1.0f, 1)), 20);
		list->AddCircle(ImVec2(knob_x, cy), hovered ? 7.5f : 6.5f, AccentU32(0.9f), 20, 1.6f);
		ImGui::SameLine(0, 10);
		if (g_font_small)
			ImGui::PushFont(g_font_small);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.52f, 0.54f, 0.63f, 1));
		ImGui::TextUnformatted(label_text.c_str());
		ImGui::PopStyleColor();
		if (g_font_small)
			ImGui::PopFont();
		ImGui::SameLine(0, 8);
		if (g_font_mono)
			ImGui::PushFont(g_font_mono);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(m_accent_r, m_accent_g, m_accent_b, 1.0f));
		ImGui::Text("%d", *value);
		ImGui::PopStyleColor();
		if (g_font_mono)
			ImGui::PopFont();
		ImGui::PopID();
		return changed;
	}

	void C_Theme::Backdrop()
	{
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImVec2 p = ImGui::GetWindowPos();
		ImVec2 sz = ImGui::GetWindowSize();
		list->AddRectFilledMultiColor(p, ImVec2(p.x + sz.x, p.y + sz.y),
			IM_COL32(19, 21, 30, 255), IM_COL32(12, 13, 18, 255), IM_COL32(9, 10, 14, 255), IM_COL32(14, 15, 22, 255));
		int glow = (int)(m_accent_r * 30);
		for (int i = 5; i >= 0; i--)
			list->AddCircleFilled(ImVec2(p.x + 240.0f, p.y + 40.0f), 300.0f - i * 46.0f, IM_COL32(glow, (int)(m_accent_g * 18), (int)(m_accent_b * 18), 5 + i * 2));
	}

	void C_Theme::StatusChip(float x, float y, const char* text, float r, float g, float b, bool pulse)
	{
		ImDrawList* list = ImGui::GetWindowDrawList();
		ImVec2 p = ImGui::GetWindowPos();
		ImVec2 ts = ImGui::CalcTextSize(text);
		float h = ts.y + 8.0f;
		float w = ts.x + 26.0f;
		ImVec2 p0 = ImVec2(p.x + x - w, p.y + y);
		ImVec2 p1 = ImVec2(p.x + x, p.y + y + h);
		list->AddRectFilled(p0, p1, ImGui::GetColorU32(ImVec4(0.09f, 0.10f, 0.13f, 0.92f)), h * 0.5f);
		list->AddRect(p0, p1, ImGui::GetColorU32(ImVec4(r, g, b, 0.25f)), h * 0.5f);
		float dot_alpha = pulse ? Pulse(NowMillis(), 0.6f) : 1.0f;
		list->AddCircleFilled(ImVec2(p0.x + 11.0f, p0.y + h * 0.5f), 3.5f, ImGui::GetColorU32(ImVec4(r, g, b, dot_alpha)));
		list->AddText(ImVec2(p0.x + 19.0f, p0.y + 4.0f), ImGui::GetColorU32(ImVec4(0.85f, 0.87f, 0.92f, 1)), text);
	}

	void C_Theme::EmptyState(const char* text)
	{
		if (g_font_small)
			ImGui::PushFont(g_font_small);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.44f, 0.46f, 0.55f, 1));
		ImGui::TextWrapped("%s", text);
		ImGui::PopStyleColor();
		if (g_font_small)
			ImGui::PopFont();
	}
}