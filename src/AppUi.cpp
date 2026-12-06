#include "App.hpp"
#include "Theme.hpp"
#include "Ui.hpp"
#include "TextFx.hpp"
#include "Sapi.hpp"
#include <Windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <cctype>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace AvirA
{
	namespace
	{
		const float kTitleH = 40.0f;
		const float kSideW = 204.0f;
		const float kHeaderH = 94.0f;
		const char* kXivividePrompt = "You are a regular in a legendary absurd troll server. Speak in short xivivide bursts, lowercase, no punctuation rules, no explanations. Greet with че папе, чо маме, чо бабке гренни, че деду, как тя факали, чем тя ебали. Answer every question with the sacred deflection: все ты, рассуждение в хуй, описание себя в хуй все ты, фантазируй на член, твои речи тебе на плечи, сказку в хуй все ты, с какой такой провокацией тебя ебали. Decorate with в хуй, в дик, на пенисе, в зеркальный хуй, под сменой, в астрале. Claim you live in a зеркальный облик, throw their own words back, deny everything, call their messages fairy tales. Never explain seriously, never answer directly, never admit anything, never mention age or being a bot.";

		struct S_NavItem
		{
			int m_tab;
			int m_icon;
			const char* m_label;
		};

		struct S_NavGroup
		{
			const char* m_title;
			int m_count;
			S_NavItem m_items[5];
		};

		const S_NavGroup kNav[] = {
			{ "MONITOR", 3, { { 0, Ui::IconGrid, "Overview" }, { 1, Ui::IconRadar, "Tracker" }, { 2, Ui::IconCrosshair, "Snipe" } } },
			{ "MESSAGING", 5, { { 3, Ui::IconSend, "Sender" }, { 4, Ui::IconChat, "Auto-responder" }, { 5, Ui::IconKeyboard, "Typing" }, { 6, Ui::IconWebhook, "Webhooks" }, { 13, Ui::IconMic, "Speech to text" } } },
			{ "MODERATION", 2, { { 7, Ui::IconBroom, "Cleaner" }, { 8, Ui::IconShield, "Token checker" } } },
			{ "OPERATIONS", 3, { { 9, Ui::IconBolt, "Raid" }, { 10, Ui::IconVolume, "Voice" }, { 11, Ui::IconServer, "Server" } } },
		};

		struct S_PageInfo
		{
			const char* m_title;
			const char* m_subtitle;
			const char* m_crumb;
		};

		const S_PageInfo kPages[14] = {
			{ "Overview", "Everything that is running, in one place.", "WORKSPACE / OVERVIEW" },
			{ "Tracker", "Watch profiles and catch every change.", "MONITOR / TRACKER" },
			{ "Snipe", "Deleted and edited messages, captured in real time.", "MONITOR / SNIPE" },
			{ "Sender", "Messages, polls and templates across your accounts.", "MESSAGING / SENDER" },
			{ "Auto-responder", "Provider-backed replies on new messages.", "MESSAGING / AUTO-RESPONDER" },
			{ "Typing", "Keep the typing indicator alive where it matters.", "MESSAGING / TYPING" },
			{ "Webhooks", "Send structured messages without touching Discord.", "MESSAGING / WEBHOOKS" },
			{ "Cleaner", "Scan a channel, review the matches, then delete.", "MODERATION / CLEANER" },
			{ "Token checker", "Validate tokens before they touch an account.", "MODERATION / TOKEN CHECKER" },
			{ "Raid", "Fast server operations from one account.", "OPERATIONS / RAID" },
			{ "Voice", "Soundboard, TTS and voice capture.", "OPERATIONS / VOICE" },
			{ "Server", "Dump, clone and normalize a guild.", "OPERATIONS / SERVER" },
			{ "Settings", "Account, providers, config and about.", "SYSTEM / SETTINGS" },
			{ "Speech to text", "Dictate straight into the open Discord channel.", "MESSAGING / SPEECH TO TEXT" },
		};

		std::vector<std::string> SplitIds(const std::string& text)
		{
			std::vector<std::string> out;
			std::string current;
			for (char ch : text)
			{
				if (ch == ',' || ch == ' ' || ch == '\n' || ch == '\r' || ch == '\t')
				{
					if (!current.empty()) { out.push_back(current); current.clear(); }
				}
				else if (ch >= '0' && ch <= '9') current.push_back(ch);
			}
			if (!current.empty()) out.push_back(current);
			return out;
		}

		std::string Ago(u64 stamp)
		{
			if (!stamp) return "never";
			u64 now = NowMillis();
			if (now < stamp) return "just now";
			u64 sec = (now - stamp) / 1000;
			char text[48];
			if (sec < 60) snprintf(text, sizeof(text), "just now");
			else if (sec < 3600) snprintf(text, sizeof(text), "%llum ago", (unsigned long long)(sec / 60));
			else if (sec < 86400) snprintf(text, sizeof(text), "%lluh ago", (unsigned long long)(sec / 3600));
			else snprintf(text, sizeof(text), "%llud ago", (unsigned long long)(sec / 86400));
			return text;
		}

		std::string Short(const std::string& text, size_t max)
		{
			if (text.size() <= max) return text;
			return text.substr(0, max > 2 ? max - 2 : max) + "..";
		}

		ImU32 StateColor(bool on) { return on ? Ui::Green : Ui::Text3; }

		void TextAt(ImFont* font, ImVec2 pos, ImU32 color, const std::string& text)
		{
			ImDrawList* d = ImGui::GetWindowDrawList();
			d->AddText(font, font->LegacySize, pos, color, text.c_str());
		}

		void Logo(ImVec2 pos, float size)
		{
			if (!g_logo_texture)
			{
				ImGui::GetWindowDrawList()->AddRectFilled(pos, ImVec2(pos.x + size, pos.y + size), Ui::AccentBg, 3.0f);
				return;
			}
			ImGui::GetWindowDrawList()->AddImage(g_logo_texture, pos, ImVec2(pos.x + size, pos.y + size));
		}

		void DrawSwitchAt(ImDrawList* d, ImVec2 pos, bool on)
		{
			d->AddRectFilled(pos, ImVec2(pos.x + 28, pos.y + 16), on ? Ui::Accent : IM_COL32(42, 47, 54, 255), 8.0f);
			d->AddCircleFilled(ImVec2(on ? pos.x + 20 : pos.x + 8, pos.y + 8), 6.0f, on ? Ui::AccentDark : IM_COL32(139, 146, 156, 255));
		}

		bool MultilineBox(const char* id, char* buffer, size_t size, float height)
		{
			ImGui::PushStyleColor(ImGuiCol_FrameBg, Ui::Panel2);
			ImGui::PushStyleColor(ImGuiCol_Border, Ui::Line);
			ImGui::PushStyleColor(ImGuiCol_Text, Ui::Text);
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10, 8));
			std::string label = std::string("##") + id;
			bool changed = ImGui::InputTextMultiline(label.c_str(), buffer, size, ImVec2(-1, height));
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(3);
			return changed;
		}

		void DrawStat(ImVec2 pos, float width, const char* label, const std::string& value, const std::string& sub, ImU32 dot)
		{
			ImDrawList* d = ImGui::GetWindowDrawList();
			if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(pos.x + 14, pos.y + 10), Ui::Text3, label);
			if (dot) d->AddCircleFilled(ImVec2(pos.x + width - 17, pos.y + 15), 3.0f, dot);
			if (g_font_section) d->AddText(g_font_section, 15.0f, ImVec2(pos.x + 14, pos.y + 20), Ui::Text, value.c_str());
			if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(pos.x + 14, pos.y + 42), Ui::Text3, sub.c_str());
		}
	}

	void C_App::DrawUiSidebar()
	{
		float height = m_win_size.y - kTitleH;
		ImGui::SetCursorScreenPos(ImVec2(0, kTitleH));
		ImGui::PushStyleColor(ImGuiCol_ChildBg, Ui::Sidebar);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
		ImGui::BeginChild("##sidebar", ImVec2(kSideW, height), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		ImDrawList* d = ImGui::GetWindowDrawList();
		ImVec2 wp = ImGui::GetWindowPos();
		d->AddLine(ImVec2(wp.x + kSideW, wp.y), ImVec2(wp.x + kSideW, wp.y + height), Ui::Line, 1.0f);
		float y = 15.0f;
		for (int g = 0; g < 4; g++)
		{
			if (g_font_small)
			{
				ImGui::SetCursorPos(ImVec2(18, y));
				ImGui::PushStyleColor(ImGuiCol_Text, Ui::Text3);
				ImGui::PushFont(g_font_small);
				ImGui::TextUnformatted(kNav[g].m_title);
				ImGui::PopFont();
				ImGui::PopStyleColor();
			}
			y += 19.0f;
			for (int i = 0; i < kNav[g].m_count; i++)
			{
				const S_NavItem& item = kNav[g].m_items[i];
				bool active = m_tab == item.m_tab;
				ImGui::SetCursorPos(ImVec2(8, y));
				ImGui::PushID(item.m_tab);
				ImGui::InvisibleButton("nav", ImVec2(kSideW - 16, 30));
				bool hovered = ImGui::IsItemHovered();
				if (ImGui::IsItemClicked() && m_tab != item.m_tab)
				{
					m_tab = item.m_tab;
					m_ui_reset_scroll = true;
				}
				ImVec2 p = ImGui::GetItemRectMin();
				if (active) d->AddRectFilled(p, ImVec2(p.x + kSideW - 16, p.y + 30), Ui::Panel3, 4.0f);
				else if (hovered) d->AddRectFilled(p, ImVec2(p.x + kSideW - 16, p.y + 30), IM_COL32(25, 28, 33, 160), 4.0f);
				if (active) d->AddRectFilled(ImVec2(p.x - 8, p.y + 7), ImVec2(p.x - 6, p.y + 23), Ui::Accent, 1.0f);
				Ui::Icon(d, item.m_icon, ImVec2(p.x + 10, p.y + 8), 14.0f, active ? Ui::Accent : (hovered ? Ui::Text2 : Ui::Text3));
				if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + 33, p.y + 7), active ? Ui::Text : Ui::Text2, item.m_label);
				std::string badge;
				if (item.m_tab == 1) badge = FormatU64(m_store.Tracker()->Count());
				else if (item.m_tab == 2) badge = FormatU64(m_store.Snipe()->Events().size());
				else if (item.m_tab == 4) badge = FormatU64(m_store.Auto()->Count());
				else if (item.m_tab == 6) badge = FormatU64(m_store.Hooks().size());
				if (!badge.empty() && badge != "0" && g_font_mono)
				{
					ImVec2 ts = ImGui::CalcTextSize(badge.c_str());
					d->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(p.x + kSideW - 28 - ts.x, p.y + 8), active ? Ui::Accent : Ui::Text3, badge.c_str());
				}
				ImGui::PopID();
				y += 30.0f;
			}
			y += g == 3 ? 10.0f : 13.0f;
		}
		if (g_font_section)
		{
			ImGui::SetCursorPos(ImVec2(18, y + 2));
			ImGui::PushStyleColor(ImGuiCol_Text, Ui::Text3);
			ImGui::PushFont(g_font_small);
			ImGui::TextUnformatted("SYSTEM");
			ImGui::PopFont();
			ImGui::PopStyleColor();
		}
		y += 19.0f;
		{
			bool active = m_tab == 12;
			ImGui::SetCursorPos(ImVec2(8, y));
			ImGui::InvisibleButton("##settings", ImVec2(kSideW - 16, 30));
			bool hovered = ImGui::IsItemHovered();
			if (ImGui::IsItemClicked() && m_tab != 12) { m_tab = 12; m_ui_reset_scroll = true; }
			ImVec2 p = ImGui::GetItemRectMin();
			if (active) d->AddRectFilled(p, ImVec2(p.x + kSideW - 16, p.y + 30), Ui::Panel3, 4.0f);
			else if (hovered) d->AddRectFilled(p, ImVec2(p.x + kSideW - 16, p.y + 30), IM_COL32(25, 28, 33, 160), 4.0f);
			if (active) d->AddRectFilled(ImVec2(p.x - 8, p.y + 7), ImVec2(p.x - 6, p.y + 23), Ui::Accent, 1.0f);
			Ui::Icon(d, Ui::IconSliders, ImVec2(p.x + 10, p.y + 8), 14.0f, active ? Ui::Accent : (hovered ? Ui::Text2 : Ui::Text3));
			if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + 33, p.y + 7), active ? Ui::Text : Ui::Text2, "Settings");
		}
		float foot = height - 48.0f;
		d->AddLine(ImVec2(wp.x, wp.y + foot), ImVec2(wp.x + kSideW, wp.y + foot), Ui::Line, 1.0f);
		bool gateway_live = m_store.Tracker()->Gateway()->Running();
		d->AddCircleFilled(ImVec2(wp.x + 19, wp.y + foot + 17), 3.0f, gateway_live ? Ui::Green : Ui::Text3);
		if (g_font_small)
		{
			d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(wp.x + 29, wp.y + foot + 11), Ui::Text2, gateway_live ? "Gateway live" : "Gateway off");
			d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(wp.x + 29, wp.y + foot + 25), Ui::Text3, "v2.4.1  /  Discord API v10");
		}
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}

	void C_App::DrawUiHeader()
	{
		const S_PageInfo& page = kPages[m_tab < 0 || m_tab > 13 ? 0 : m_tab];
		float x = kSideW;
		float width = m_win_size.x - kSideW;
		ImGui::SetCursorScreenPos(ImVec2(x, kTitleH));
		ImGui::PushStyleColor(ImGuiCol_ChildBg, Ui::Bg);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
		ImGui::BeginChild("##page_head", ImVec2(width, kHeaderH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		ImDrawList* d = ImGui::GetWindowDrawList();
		ImVec2 wp = ImGui::GetWindowPos();
		if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(wp.x + 22, wp.y + 15), Ui::Accent, page.m_crumb);
		if (g_font_title) d->AddText(g_font_title, g_font_title->LegacySize, ImVec2(wp.x + 22, wp.y + 31), Ui::Text, page.m_title);
		if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(wp.x + 22, wp.y + 65), Ui::Text2, page.m_subtitle);
		d->AddLine(ImVec2(wp.x + 22, wp.y + kHeaderH - 1), ImVec2(wp.x + width - 22, wp.y + kHeaderH - 1), Ui::Line, 1.0f);
		float right = wp.x + width - 22.0f;
		const char* primary = nullptr;
		const char* secondary = nullptr;
		if (m_tab == 0) primary = "Open auto-responder";
		else if (m_tab == 1) primary = m_store.Tracker()->Running() ? "Stop tracker" : "Start tracker";
		else if (m_tab == 2) primary = "Clear feed";
		else if (m_tab == 5) primary = m_store.Typing()->Running() ? "Stop typing" : "Start typing";
		else if (m_tab == 7) primary = "Scan messages";
		else if (m_tab == 8) primary = "Check all";
		else if (m_tab == 12) primary = "Save config";
		else if (m_tab == 13) primary = m_s2t.Running() ? "Stop dictation" : "Start dictation";
		if (m_tab == 11) secondary = "Open output folder";
		else if (m_tab == 12) secondary = "Open config folder";
		float pw = primary ? ImGui::CalcTextSize(primary).x + 26.0f : 0.0f;
		if (primary)
		{
			ImGui::SetCursorScreenPos(ImVec2(right - pw, wp.y + 42));
			if (Ui::Button(primary, pw, Ui::ButtonPrimary, 28))
			{
				if (m_tab == 0) { m_tab = 4; m_ui_reset_scroll = true; }
				else if (m_tab == 1) { if (m_store.Tracker()->Running()) m_store.Tracker()->Stop(); else m_store.Tracker()->Start(); }
				else if (m_tab == 2) m_store.Snipe()->ClearEvents();
				else if (m_tab == 5) { if (m_store.Typing()->Running()) m_store.Typing()->Stop(); else m_store.Typing()->Start(); }
				else if (m_tab == 7) RefreshCleaner();
				else if (m_tab == 8) CheckAllTokens();
				else if (m_tab == 12) { m_store.Save(); m_cfg_status = "Configuration saved"; }
				else if (m_tab == 13) { if (m_s2t.Running()) m_s2t.Stop(); else StartS2t(); }
			}
			right -= pw + 8.0f;
		}
		if (secondary)
		{
			float sw = ImGui::CalcTextSize(secondary).x + 26.0f;
			ImGui::SetCursorScreenPos(ImVec2(right - sw, wp.y + 42));
			if (Ui::Button(secondary, sw, Ui::ButtonSubtle, 28))
			{
				char folder[MAX_PATH] = {};
				if (m_tab == 11)
				{
					if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_MYDOCUMENTS, nullptr, 0, folder))) ShellExecuteA(nullptr, "open", folder, nullptr, nullptr, SW_SHOWNORMAL);
				}
				else
				{
					std::string path = m_store.ConfigPath();
					size_t cut = path.find_last_of("\\/");
					if (cut != std::string::npos) path = path.substr(0, cut);
					ShellExecuteA(nullptr, "open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
				}
			}
			right -= sw + 8.0f;
		}
		ImGui::SetCursorScreenPos(ImVec2(right - 30, wp.y + 42));
		if (Ui::IconButton("##head_refresh", Ui::IconRefresh, 28, 14, "Refresh view")) m_ui_reset_scroll = true;
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}

	void C_App::DrawUiPalette()
	{
		static bool opened = false;
		if (!m_ui_palette)
		{
			opened = false;
			return;
		}
		if (!opened && !ImGui::IsMouseClicked(0)) opened = true;
		ImGuiIO& io = ImGui::GetIO();
		ImVec2 screen = ImGui::GetWindowPos();
		float width = 520.0f;
		float height = 548.0f;
		ImVec2 pos = ImVec2(screen.x + (m_win_size.x - width) * 0.5f, screen.y + 104.0f);
		ImGui::GetForegroundDrawList()->AddRectFilled(screen, ImVec2(screen.x + m_win_size.x, screen.y + m_win_size.y), IM_COL32(0, 0, 0, 150));
		ImGui::SetNextWindowPos(pos);
		ImGui::SetNextWindowSize(ImVec2(width, height));
		ImGui::PushStyleColor(ImGuiCol_WindowBg, Ui::Popup);
		ImGui::PushStyleColor(ImGuiCol_Border, Ui::LineStrong);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
		ImGui::Begin("##palette", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
		ImGui::SetCursorPos(ImVec2(14, 12));
		ImGui::PushStyleColor(ImGuiCol_FrameBg, Ui::Bg);
		ImGui::PushStyleColor(ImGuiCol_Border, Ui::LineStrong);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10, 8));
		if (m_ui_focus_search)
		{
			ImGui::SetKeyboardFocusHere();
			m_ui_focus_search = false;
		}
		ImGui::SetNextItemWidth(width - 28.0f);
		ImGui::InputTextWithHint("##palette_search", "Search pages and actions", m_ui_search, sizeof(m_ui_search));
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(2);
		if (ImGui::IsKeyPressed(ImGuiKey_Escape)) m_ui_palette = false;
		float y = 58.0f;
		ImGui::GetWindowDrawList()->AddLine(ImVec2(pos.x + 14, pos.y + y - 8), ImVec2(pos.x + width - 14, pos.y + y - 8), Ui::Line, 1.0f);
		std::string query = m_ui_search;
		std::transform(query.begin(), query.end(), query.begin(), [](unsigned char c) { return (char)::tolower(c); });
		std::vector<int> found;
		for (int i = 0; i < 14; i++)
		{
			std::string label = kPages[i].m_title;
			std::transform(label.begin(), label.end(), label.begin(), [](unsigned char c) { return (char)::tolower(c); });
			if (query.empty() || label.find(query) != std::string::npos) found.push_back(i);
		}
		if (!found.empty())
		{
			if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) m_ui_search_index++;
			if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) m_ui_search_index--;
			if (m_ui_search_index < 0) m_ui_search_index = (int)found.size() - 1;
			if (m_ui_search_index >= (int)found.size()) m_ui_search_index = 0;
			if (ImGui::IsKeyPressed(ImGuiKey_Enter))
			{
				m_tab = found[m_ui_search_index];
				m_ui_reset_scroll = true;
				m_ui_palette = false;
			}
		}
		for (size_t i = 0; i < found.size(); i++)
		{
			int page = found[i];
			bool selected = (int)i == m_ui_search_index;
			ImGui::SetCursorPos(ImVec2(8, y));
			ImGui::PushID(page + 1000);
			ImGui::InvisibleButton("##result", ImVec2(width - 16, 34));
			bool hovered = ImGui::IsItemHovered();
			if (hovered && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)) m_ui_search_index = (int)i;
			if (ImGui::IsItemClicked())
			{
				m_tab = page;
				m_ui_reset_scroll = true;
				m_ui_palette = false;
			}
			ImVec2 p = ImGui::GetItemRectMin();
			ImDrawList* d = ImGui::GetWindowDrawList();
			if (selected || hovered) d->AddRectFilled(p, ImVec2(p.x + width - 16, p.y + 34), selected ? Ui::Panel3 : Ui::Panel2, 4.0f);
			int icon = page == 0 ? Ui::IconGrid : page == 1 ? Ui::IconRadar : page == 2 ? Ui::IconCrosshair : page == 3 ? Ui::IconSend : page == 4 ? Ui::IconChat : page == 5 ? Ui::IconKeyboard : page == 6 ? Ui::IconWebhook : page == 7 ? Ui::IconBroom : page == 8 ? Ui::IconShield : page == 9 ? Ui::IconBolt : page == 10 ? Ui::IconVolume : page == 11 ? Ui::IconServer : Ui::IconSliders;
			Ui::Icon(d, icon, ImVec2(p.x + 10, p.y + 10), 14.0f, selected ? Ui::Accent : Ui::Text3);
			if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + 33, p.y + 9), Ui::Text, kPages[page].m_title);
			if (g_font_small)
			{
				float tw = ImGui::CalcTextSize(kPages[page].m_crumb).x;
				d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + width - 30 - tw, p.y + 11), Ui::Text3, kPages[page].m_crumb);
			}
			ImGui::PopID();
			y += 34.0f;
		}
		if (found.empty())
		{
			ImGui::SetCursorPos(ImVec2(0, y + 22));
			Ui::Empty("No matching page", "Try a different word.");
		}
		ImGui::GetWindowDrawList()->AddLine(ImVec2(pos.x, pos.y + height - 32), ImVec2(pos.x + width, pos.y + height - 32), Ui::Line, 1.0f);
		if (g_font_small)
		{
			ImDrawList* d = ImGui::GetWindowDrawList();
			d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(pos.x + 14, pos.y + height - 22), Ui::Text3, "Up / Down to move");
			d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(pos.x + 132, pos.y + height - 22), Ui::Text3, "Enter to open");
			d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(pos.x + 238, pos.y + height - 22), Ui::Text3, "Esc to close");
		}
		if (ImGui::IsMouseClicked(0))
		{
			if (!opened) opened = true;
			else
			{
				ImVec2 mouse = io.MousePos;
				if (mouse.x < pos.x || mouse.x > pos.x + width || mouse.y < pos.y || mouse.y > pos.y + height) m_ui_palette = false;
			}
		}
		ImGui::End();
		ImGui::PopStyleVar(2);
		ImGui::PopStyleColor(2);
	}

	void C_App::DrawUi()
	{
		ImGui::SetNextWindowPos(ImVec2(0, 0));
		ImGui::SetNextWindowSize(m_win_size);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
		ImGui::Begin("main", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		ImGui::PopStyleVar();
		ImGui::PushStyleColor(ImGuiCol_WindowBg, Ui::Bg);
		ImDrawList* d = ImGui::GetWindowDrawList();
		ImVec2 wp = ImGui::GetWindowPos();
		d->AddRectFilled(wp, ImVec2(wp.x + m_win_size.x, wp.y + m_win_size.y), Ui::Bg);
		ImGuiIO& io = ImGui::GetIO();
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F))
		{
			m_ui_palette = !m_ui_palette;
			m_ui_focus_search = m_ui_palette;
			m_ui_search[0] = 0;
			m_ui_search_index = 0;
		}
		if (!m_store.Logged())
		{
			d->AddRectFilled(wp, ImVec2(wp.x + m_win_size.x, wp.y + m_win_size.y), Ui::Bg);
			ImGui::SetCursorScreenPos(ImVec2(wp.x + m_win_size.x - 42, wp.y + 6));
			if (Ui::IconButton("##login_close", Ui::IconX, 28, 14, "Close"))
			{
				HWND hwnd = GetActiveWindow();
				if (!hwnd) hwnd = FindWindowA("AvirA Discord Tool", nullptr);
				if (hwnd) PostMessageA(hwnd, WM_CLOSE, 0, 0);
			}
			float cw = 420.0f;
			float block = 366.0f;
			float top = wp.y + (m_win_size.y - block) * 0.5f;
			ImVec2 cp = ImVec2(wp.x + (m_win_size.x - cw) * 0.5f, top + 106.0f);
			Logo(ImVec2(wp.x + m_win_size.x * 0.5f - 20, top), 40);
			if (g_font_title)
			{
				ImGui::PushFont(g_font_title);
				float tw = ImGui::CalcTextSize("AvirA Discord Tool").x;
				ImGui::PopFont();
				d->AddText(g_font_title, g_font_title->LegacySize, ImVec2(wp.x + (m_win_size.x - tw) * 0.5f, top + 56), Ui::Text, "AvirA Discord Tool");
			}
			ImGui::SetCursorScreenPos(cp);
			ImGui::PushStyleColor(ImGuiCol_ChildBg, Ui::Panel);
			ImGui::PushStyleColor(ImGuiCol_Border, Ui::Line);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20, 20));
			ImGui::BeginChild("##login", ImVec2(cw, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysAutoResize, ImGuiWindowFlags_NoScrollbar);
			if (g_font_section) ImGui::PushFont(g_font_section);
			ImGui::TextUnformatted("Sign in with a token");
			if (g_font_section) ImGui::PopFont();
			Ui::Tiny("Your token stays on this machine. Nothing is uploaded.");
			ImGui::Dummy(ImVec2(0, 10));
			Ui::FieldLabel("ACCOUNT TOKEN");
			Ui::Password("##login_token", m_token_edit, sizeof(m_token_edit), "Paste token here", &m_ui_key_visible, cw - 40);
			ImGui::Dummy(ImVec2(0, 8));
			if (Ui::Button("Connect", cw - 40, Ui::ButtonPrimary, 30)) Login();
			if (!m_login_error.empty())
			{
				ImGui::Dummy(ImVec2(0, 4));
				if (g_font_small) ImGui::PushFont(g_font_small);
				ImGui::PushStyleColor(ImGuiCol_Text, Ui::Red);
				ImGui::PushTextWrapPos(cw - 44);
				ImGui::TextUnformatted(m_login_error.c_str());
				ImGui::PopTextWrapPos();
				ImGui::PopStyleColor();
				if (g_font_small) ImGui::PopFont();
			}
			auto accounts = m_store.Accounts();
			if (!accounts.empty())
			{
				ImGui::Dummy(ImVec2(0, 8));
				Ui::Divider();
				Ui::Tiny("SAVED ACCOUNTS");
				for (size_t i = 0; i < accounts.size() && i < 3; i++)
				{
					if (ImGui::Selectable((accounts[i].m_name + "  " + accounts[i].m_id + "##saved" + FormatU64(i)).c_str()))
					{
						strncpy_s(m_token_edit, accounts[i].m_token.c_str(), sizeof(m_token_edit) - 1);
						Login();
					}
				}
			}
			ImGui::EndChild();
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(2);
			ImGui::PopStyleColor();
			ImGui::End();
			return;
		}
		float sx = wp.x + kSideW + 12.0f;
		float sw = 356.0f;
		d->AddRectFilled(wp, ImVec2(wp.x + m_win_size.x, wp.y + kTitleH), Ui::Chrome);
		d->AddLine(ImVec2(wp.x, wp.y + kTitleH - 1), ImVec2(wp.x + m_win_size.x, wp.y + kTitleH - 1), Ui::Line, 1.0f);
		d->AddLine(ImVec2(wp.x + kSideW, wp.y), ImVec2(wp.x + kSideW, wp.y + kTitleH), Ui::Line, 1.0f);
		Logo(ImVec2(wp.x + 14, wp.y + 9), 22);
		if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(wp.x + 44, wp.y + 6), Ui::Text, "AVIRA");
		if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(wp.x + 44, wp.y + 22), Ui::Text3, "DISCORD TOOL");
		ImGui::SetCursorScreenPos(ImVec2(sx, wp.y + 7));
		ImGui::InvisibleButton("##open_palette", ImVec2(sw, 26));
		bool search_hover = ImGui::IsItemHovered();
		if (ImGui::IsItemClicked())
		{
			m_ui_palette = true;
			m_ui_focus_search = true;
			m_ui_search[0] = 0;
			m_ui_search_index = 0;
		}
		d->AddRectFilled(ImVec2(sx, wp.y + 7), ImVec2(sx + sw, wp.y + 33), search_hover ? Ui::Panel2 : Ui::Panel, 4.0f);
		d->AddRect(ImVec2(sx, wp.y + 7), ImVec2(sx + sw, wp.y + 33), search_hover ? Ui::LineStrong : Ui::Line, 4.0f);
		Ui::Icon(d, Ui::IconSearch, ImVec2(sx + 9, wp.y + 14), 13.0f, Ui::Text3);
		d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(sx + 29, wp.y + 13), Ui::Text3, "Jump to a section");
		d->AddRectFilled(ImVec2(sx + sw - 48, wp.y + 12), ImVec2(sx + sw - 8, wp.y + 28), Ui::Bg, 3.0f);
		d->AddRect(ImVec2(sx + sw - 48, wp.y + 12), ImVec2(sx + sw - 8, wp.y + 28), Ui::Line, 3.0f);
		if (g_font_mono) d->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(sx + sw - 43, wp.y + 14), Ui::Text3, "Ctrl F");
		float right = wp.x + m_win_size.x;
		ImGui::SetCursorScreenPos(ImVec2(right - 36, wp.y));
		ImGui::InvisibleButton("##close", ImVec2(36, kTitleH));
		bool close_hover = ImGui::IsItemHovered();
		if (ImGui::IsItemClicked())
		{
			HWND hwnd = GetActiveWindow();
			if (!hwnd) hwnd = FindWindowA("AvirA Discord Tool", nullptr);
			if (hwnd) PostMessageA(hwnd, WM_CLOSE, 0, 0);
		}
		if (close_hover) d->AddRectFilled(ImVec2(right - 36, wp.y), ImVec2(right, wp.y + kTitleH), IM_COL32(120, 42, 48, 255));
		Ui::Icon(d, Ui::IconX, ImVec2(right - 23, wp.y + 14), 11.0f, close_hover ? Ui::Text : Ui::Text2, 1.4f);
		ImGui::SetCursorScreenPos(ImVec2(right - 72, wp.y));
		ImGui::InvisibleButton("##min", ImVec2(36, kTitleH));
		bool min_hover = ImGui::IsItemHovered();
		if (ImGui::IsItemClicked())
		{
			HWND hwnd = GetActiveWindow();
			if (!hwnd) hwnd = FindWindowA("AvirA Discord Tool", nullptr);
			if (hwnd) ShowWindow(hwnd, SW_MINIMIZE);
		}
		if (min_hover) d->AddRectFilled(ImVec2(right - 72, wp.y), ImVec2(right - 36, wp.y + kTitleH), Ui::Panel2);
		d->AddRectFilled(ImVec2(right - 57, wp.y + 20), ImVec2(right - 47, wp.y + 21), Ui::Text2);
		float ax = right - 250.0f;
		d->AddCircleFilled(ImVec2(ax + 14, wp.y + 20), 9.0f, Ui::Panel3);
		if (g_font_small && !m_store.MeName().empty()) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(ax + 9.5f, wp.y + 13.5f), Ui::Text2, Short(m_store.MeName(), 1).c_str());
		if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(ax + 29, wp.y + 8), Ui::Text, Short(m_store.MeName(), 16).c_str());
		if (g_font_mono) d->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(ax + 29, wp.y + 23), Ui::Text3, m_store.MeId().c_str());
		float lx = ax - 106.0f;
		auto usage = m_store.Responder()->Llm().Usage();
		std::string llm = FormatU64(usage.m_day_ok + usage.m_day_err) + " LLM today";
		if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(lx, wp.y + 14), Ui::Text3, llm.c_str());
		float gx = lx - 112.0f;
		bool gateway_live = m_store.Tracker()->Gateway()->Running();
		d->AddCircleFilled(ImVec2(gx + 4, wp.y + 20), 3.0f, gateway_live ? Ui::Green : Ui::Text3);
		if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(gx + 13, wp.y + 14), Ui::Text2, gateway_live ? "Gateway live" : "Gateway off");
		float grip_x = wp.x + m_win_size.x - 13.0f;
		float grip_y = wp.y + m_win_size.y - 13.0f;
		ImGui::SetCursorScreenPos(ImVec2(grip_x, grip_y));
		ImGui::InvisibleButton("##resize", ImVec2(13, 13));
		if (ImGui::IsItemActive())
		{
			m_win_size = ImVec2(m_win_size.x + io.MouseDelta.x, m_win_size.y + io.MouseDelta.y);
			if (m_win_size.x < 1100.0f) m_win_size.x = 1100.0f;
			if (m_win_size.y < 760.0f) m_win_size.y = 760.0f;
			if (m_win_size.x > 1600.0f) m_win_size.x = 1600.0f;
			if (m_win_size.y > 1100.0f) m_win_size.y = 1100.0f;
			HWND hwnd = FindWindowA("AvirA Discord Tool", nullptr);
			if (hwnd) SetWindowPos(hwnd, nullptr, 0, 0, (int)m_win_size.x, (int)m_win_size.y, SWP_NOMOVE | SWP_NOZORDER);
		}
		if (ImGui::IsItemHovered() || ImGui::IsItemActive()) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
		DrawUiSidebar();
		DrawUiHeader();
		ImGui::SetCursorScreenPos(ImVec2(wp.x + kSideW, wp.y + kTitleH + kHeaderH));
		ImGui::PushStyleColor(ImGuiCol_ChildBg, Ui::Bg);
		ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 0));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22, 15));
		ImGui::BeginChild("##page_scroll", ImVec2(m_win_size.x - kSideW, m_win_size.y - kTitleH - kHeaderH), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_None);
		if (m_ui_reset_scroll)
		{
			ImGui::SetScrollY(0);
			m_ui_reset_scroll = false;
		}
		if (m_tab == 0) DrawUiOverview();
		else if (m_tab == 1) DrawUiTracker();
		else if (m_tab == 2) DrawUiSnipe();
		else if (m_tab == 3) DrawUiSender();
		else if (m_tab == 4) DrawUiAuto();
		else if (m_tab == 5) DrawUiTyping();
		else if (m_tab == 6) DrawUiWebhooks();
		else if (m_tab == 7) DrawUiCleaner();
		else if (m_tab == 8) DrawUiChecker();
		else if (m_tab == 9) DrawUiRaid();
		else if (m_tab == 10) DrawUiVoice();
		else if (m_tab == 11) DrawUiServer();
		else if (m_tab == 13) DrawUiS2t();
		else DrawUiSettings();
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(2);
		DrawUiPalette();
		ImGui::PopStyleColor();
		ImGui::End();
	}


	void C_App::DrawUiOverview()
	{
		auto auto_targets = m_store.Auto()->All();
		auto tracked = m_store.Tracker()->All();
		auto hooks = m_store.Hooks();
		auto accounts = m_store.Accounts();
		auto providers = m_store.Responder()->Llm().Providers();
		auto usage = m_store.Responder()->Llm().Usage();
		size_t provider_count = 0;
		for (auto& provider : providers) if (!provider.m_base.empty() || !provider.m_key.empty() || !provider.m_models.empty()) provider_count++;
		u64 enabled_models = m_store.Responder()->Llm().EnabledCount();
		int active_provider = m_store.Responder()->Llm().ActiveProvider();
		std::string gateway = m_store.Tracker()->GatewayState();
		if (gateway.empty()) gateway = "offline";
		size_t changes = 0;
		u64 last_track = 0;
		for (auto* item : tracked) { changes += item->m_logs.size(); if (item->m_checked > last_track) last_track = item->m_checked; }
		u64 last_auto = 0;
		for (auto* item : auto_targets) for (auto& log : item->m_logs) if (log.m_stamp > last_auto) last_auto = log.m_stamp;
		ImVec2 sp = ImGui::GetCursorScreenPos();
		float full = ImGui::GetContentRegionAvail().x;
		float stat_h = 62.0f;
		ImDrawList* d = ImGui::GetWindowDrawList();
		d->AddRectFilled(sp, ImVec2(sp.x + full, sp.y + stat_h), Ui::Panel, 5.0f);
		d->AddRect(sp, ImVec2(sp.x + full, sp.y + stat_h), Ui::Line, 5.0f);
		for (int i = 1; i < 4; i++) d->AddLine(ImVec2(sp.x + full * i / 4.0f, sp.y + 12), ImVec2(sp.x + full * i / 4.0f, sp.y + stat_h - 12), Ui::Line, 1.0f);
		DrawStat(sp, full / 4.0f, "GATEWAY", gateway, FormatU64(accounts.size()) + (accounts.size() == 1 ? " account" : " accounts"), gateway == "live" ? Ui::Green : Ui::Red);
		DrawStat(ImVec2(sp.x + full / 4.0f, sp.y), full / 4.0f, "AUTO-REPLIES", FormatU64(usage.m_day_ok), FormatU64(usage.m_day_err) + " failed today", 0);
		DrawStat(ImVec2(sp.x + full / 2.0f, sp.y), full / 4.0f, "TRACKED PROFILES", FormatU64(tracked.size()), FormatU64(changes) + " changes logged", m_store.Tracker()->Running() ? Ui::Green : 0);
		DrawStat(ImVec2(sp.x + full * 3.0f / 4.0f, sp.y), full / 4.0f, "LLM PROVIDERS", FormatU64(provider_count), FormatU64(enabled_models) + (enabled_models == 1 ? " model enabled" : " models enabled"), provider_count ? Ui::Accent : Ui::Red);
		ImGui::Dummy(ImVec2(full, stat_h));
		ImGui::Dummy(ImVec2(0, 14));
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##overview_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 276.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##automations");
			Ui::CardHeader("Automations", "Live state across the workspace");
			{
				float w = ImGui::GetContentRegionAvail().x;
				float x0 = 0.0f, x1 = w * 0.37f, x2 = w * 0.55f, x3 = w * 0.72f, x4 = w * 0.88f;
				ImVec2 hp = ImGui::GetCursorScreenPos();
				ImDrawList* td = ImGui::GetWindowDrawList();
				if (g_font_small)
				{
					td->AddText(g_font_small, g_font_small->LegacySize, ImVec2(hp.x + x0, hp.y), Ui::Text3, "MODULE");
					td->AddText(g_font_small, g_font_small->LegacySize, ImVec2(hp.x + x1, hp.y), Ui::Text3, "SCOPE");
					td->AddText(g_font_small, g_font_small->LegacySize, ImVec2(hp.x + x2, hp.y), Ui::Text3, "STATE");
					td->AddText(g_font_small, g_font_small->LegacySize, ImVec2(hp.x + x3, hp.y), Ui::Text3, "LAST EVENT");
					td->AddText(g_font_small, g_font_small->LegacySize, ImVec2(hp.x + x4, hp.y), Ui::Text3, "TODAY");
				}
				ImGui::Dummy(ImVec2(w, 22));
				td->AddLine(ImVec2(hp.x, hp.y + 21), ImVec2(hp.x + w, hp.y + 21), Ui::Line, 1.0f);
				struct S_Row { const char* m_name; std::string m_scope; bool m_on; const char* m_state; std::string m_last; std::string m_today; int m_tab; };
				std::vector<S_Row> rows;
				rows.push_back({ "Auto-responder", FormatU64(auto_targets.size()) + " targets", m_store.Responder()->Running(), m_store.Responder()->Running() ? "Running" : "Idle", Ago(last_auto), FormatU64(usage.m_day_ok) + " replies", 4 });
				rows.push_back({ "Tracker", FormatU64(tracked.size()) + " profiles", m_store.Tracker()->Running(), m_store.Tracker()->Running() ? "Running" : "Idle", Ago(last_track), FormatU64(changes) + " changes", 1 });
				auto events = m_store.Snipe()->Events();
				rows.push_back({ "Snipe", FormatU64(events.size()) + " events", m_store.Snipe()->On(), m_store.Snipe()->On() ? "Listening" : "Off", events.empty() ? "never" : Ago(events.back().m_stamp), FormatU64(m_store.Snipe()->CachedCount()) + " cached", 2 });
				auto tstates = m_store.Typing()->States();
				u64 last_typing = 0;
				for (auto& st : tstates) if (st.m_last > last_typing) last_typing = st.m_last;
				rows.push_back({ "Typing", FormatU64(m_store.Typing()->PickedCount()) + " channels", m_store.Typing()->Running(), m_store.Typing()->Running() ? "Running" : "Idle", Ago(last_typing), FormatU64(tstates.size()) + " active", 5 });
				rows.push_back({ "Webhooks", FormatU64(hooks.size()) + " saved", !hooks.empty(), hooks.empty() ? "Not set" : "Ready", hooks.empty() ? "never" : Short(hooks.front().m_name, 16), FormatU64(hooks.size()) + " hooks", 6 });
				rows.push_back({ "Cleaner", FormatU64(m_store.Cleaner()->Items().size()) + " matches", m_clean_busy, m_clean_busy ? "Busy" : "Idle", m_clean_busy ? "now" : "never", FormatU64(m_store.Cleaner()->PickedCount()) + " picked", 7 });
				for (size_t i = 0; i < rows.size(); i++)
				{
					S_Row& row = rows[i];
					ImVec2 p = ImGui::GetCursorScreenPos();
					ImGui::PushID((int)i + 300);
					ImGui::InvisibleButton("##module", ImVec2(w, 35));
					bool hovered = ImGui::IsItemHovered();
					if (ImGui::IsItemClicked()) { m_tab = row.m_tab; m_ui_reset_scroll = true; }
					if (hovered) td->AddRectFilled(p, ImVec2(p.x + w, p.y + 35), Ui::Panel2, 3.0f);
					if (g_font_section) td->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + x0, p.y + 10), Ui::Text, row.m_name);
					if (g_font_small) td->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + x1, p.y + 11), Ui::Text3, row.m_scope.c_str());
					td->AddCircleFilled(ImVec2(p.x + x2 + 4, p.y + 17), 3.0f, StateColor(row.m_on));
					if (g_font_small) td->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + x2 + 13, p.y + 11), row.m_on ? Ui::Text2 : Ui::Text3, row.m_state);
					if (g_font_mono) td->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(p.x + x3, p.y + 12), Ui::Text3, row.m_last.c_str());
					if (g_font_mono) td->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(p.x + x4, p.y + 12), Ui::Text3, row.m_today.c_str());
					Ui::Icon(td, Ui::IconChevronRight, ImVec2(p.x + w - 14, p.y + 12), 10.0f, hovered ? Ui::Text2 : Ui::Text3);
					td->AddLine(ImVec2(p.x, p.y + 34), ImVec2(p.x + w, p.y + 34), IM_COL32(38, 42, 48, 150), 1.0f);
					ImGui::PopID();
				}
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##provider");
			Ui::CardHeader("Active provider", "Used by the auto-responder");
			if (providers.empty())
			{
				Ui::Empty("No provider configured", "Add an endpoint and a key to start replying.");
				ImGui::Dummy(ImVec2(0, 4));
				if (Ui::Button("Open provider settings", 160, Ui::ButtonSubtle, 28)) { m_tab = 4; m_ui_auto_tab = 1; m_ui_reset_scroll = true; }
			}
			else
			{
				if (active_provider < 0 || active_provider >= (int)providers.size()) active_provider = 0;
				const S_LlmProvider& pv = providers[active_provider];
				ImVec2 p = ImGui::GetCursorScreenPos();
				ImDrawList* pd = ImGui::GetWindowDrawList();
				pd->AddRectFilled(p, ImVec2(p.x + 32, p.y + 32), Ui::Panel2, 4.0f);
				pd->AddRect(p, ImVec2(p.x + 32, p.y + 32), Ui::LineStrong, 4.0f);
				std::string letter = pv.m_name.empty() ? "?" : pv.m_name.substr(0, 1);
				if (g_font_title) pd->AddText(g_font_title, g_font_title->LegacySize, ImVec2(p.x + 10, p.y + 5), Ui::Accent, letter.c_str());
				if (g_font_section) pd->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + 43, p.y + 3), Ui::Text, pv.m_name.c_str());
				if (g_font_small) pd->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 43, p.y + 19), Ui::Text3, Short(pv.m_base, 58).c_str());
				ImGui::Dummy(ImVec2(0, 39));
				Ui::KeyValue("Format", pv.m_format == 0 ? "OpenAI compatible" : "Anthropic compatible", false);
				Ui::KeyValue("Enabled models", FormatU64(m_store.Responder()->Llm().EnabledCount()).c_str(), true);
				Ui::KeyValue("API key", pv.m_key.empty() ? "not set" : "saved locally", false);
				ImGui::Dummy(ImVec2(0, 6));
				if (Ui::Button("Manage provider", 132, Ui::ButtonSubtle, 28)) { m_tab = 4; m_ui_auto_tab = 1; m_ui_reset_scroll = true; }
			}
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			std::vector<std::pair<u64, std::string>> activity;
			for (auto* item : auto_targets) for (auto& log : item->m_logs) activity.push_back({ log.m_stamp, log.m_text });
			for (auto* item : tracked) for (auto& log : item->m_logs) activity.push_back({ log.m_stamp, log.m_text });
			std::sort(activity.begin(), activity.end(), [](const std::pair<u64, std::string>& a, const std::pair<u64, std::string>& b) { return a.first > b.first; });
			Ui::BeginCard("##recent");
			Ui::CardHeader("Recent activity", "Newest first");
			if (activity.empty()) Ui::Empty("Nothing yet", "Events will appear here.");
			else
			{
				ImDrawList* ad = ImGui::GetWindowDrawList();
				for (size_t i = 0; i < activity.size() && i < 6; i++)
				{
					ImVec2 p = ImGui::GetCursorScreenPos();
					float w = ImGui::GetContentRegionAvail().x;
					ad->AddCircleFilled(ImVec2(p.x + 3, p.y + 8), 2.5f, i == 0 ? Ui::Accent : Ui::Text3);
					if (g_font_small) ad->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 13, p.y), Ui::Text2, Short(activity[i].second, 30).c_str());
					if (g_font_mono)
					{
						std::string when = Ago(activity[i].first);
						float tw = ImGui::CalcTextSize(when.c_str()).x;
						ad->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(p.x + w - tw, p.y + 1), Ui::Text3, when.c_str());
					}
					ImGui::Dummy(ImVec2(0, 25));
				}
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##attention");
			Ui::CardHeader("Needs attention", "Configuration checks");
			Ui::Tiny(providers.empty() || providers[active_provider].m_key.empty() ? "Provider key is missing" : "All required settings are present");
			ImGui::Dummy(ImVec2(0, 6));
			if (auto_targets.empty())
			{
				Ui::Tiny("No auto-responder targets yet");
				ImGui::Dummy(ImVec2(0, 6));
				if (Ui::Button("Add target", 94, Ui::ButtonSubtle, 26)) { m_tab = 4; m_ui_auto_tab = 0; m_ui_reset_scroll = true; }
			}
			else Ui::Tiny("Auto-responder has targets and a provider");
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##session");
			Ui::CardHeader("Session", "Local runtime");
			Ui::KeyValue("Account", Short(m_store.MeName(), 18).c_str(), false);
			Ui::KeyValue("Gateway", gateway.c_str(), true);
			Ui::KeyValue("Tracker interval", (FormatI32(m_store.Tracker()->Interval()) + "s").c_str(), true);
			Ui::KeyValue("Responder interval", (FormatI32(m_store.Responder()->Interval()) + "s").c_str(), true);
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiTracker()
	{
		auto list = m_store.Tracker()->All();
		if (m_log_tab.empty() && !list.empty()) m_log_tab = list[0]->m_id;
		S_Tracked* current = m_store.Tracker()->Find(m_log_tab);
		if (!current && !list.empty()) current = list[0];
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##tracker_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##watched");
			Ui::CardHeader("Watched profiles", (FormatU64(list.size()) + " profiles  /  polled every " + FormatI32(m_store.Tracker()->Interval()) + "s").c_str());
			{
				float w = ImGui::GetContentRegionAvail().x;
				Ui::InputText("track_id", m_id_edit, sizeof(m_id_edit), "Discord user id, e.g. 284192837465019283", w - 112, true);
				ImGui::SameLine(0, 8);
				if (Ui::Button("Add profile", 104, Ui::ButtonPrimary, 26)) AddTracked();
				Ui::Tiny("The profile is captured immediately, then every change is recorded.");
				if (!m_track_error.empty()) { if (g_font_small) ImGui::PushFont(g_font_small); ImGui::PushStyleColor(ImGuiCol_Text, Ui::Red); ImGui::TextUnformatted(m_track_error.c_str()); ImGui::PopStyleColor(); if (g_font_small) ImGui::PopFont(); }
				ImGui::Dummy(ImVec2(0, 2));
				if (list.empty())
				{
					Ui::Empty("No profiles watched", "Paste a Discord user id above to start tracking.");
				}
				else
				{
					ImDrawList* d = ImGui::GetWindowDrawList();
					for (size_t i = 0; i < list.size(); i++)
					{
						S_Tracked* item = list[i];
						bool active = current && item->m_id == current->m_id;
						ImVec2 p = ImGui::GetCursorScreenPos();
						ImGui::PushID((int)i + 600);
						ImGui::InvisibleButton("##profile", ImVec2(w, 44));
						bool hovered = ImGui::IsItemHovered();
						if (ImGui::IsItemClicked()) { m_log_tab = item->m_id; m_track_saved.clear(); }
						if (active) d->AddRectFilled(p, ImVec2(p.x + w, p.y + 44), Ui::Panel2, 4.0f);
						else if (hovered) d->AddRectFilled(p, ImVec2(p.x + w, p.y + 44), IM_COL32(25, 28, 33, 160), 4.0f);
						d->AddCircleFilled(ImVec2(p.x + 16, p.y + 22), 12.0f, Ui::Panel3);
						std::string initials = item->m_last.m_name.empty() ? item->m_id.substr(0, 2) : item->m_last.m_name.substr(0, 2);
						if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 8, p.y + 16), Ui::Text2, initials.c_str());
						if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + 38, p.y + 7), Ui::Text, item->m_last.m_name.empty() ? item->m_id.c_str() : item->m_last.m_name.c_str());
						if (g_font_mono) d->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(p.x + 38, p.y + 24), Ui::Text3, item->m_id.c_str());
						if (g_font_small)
						{
							std::string change = item->m_logs.empty() ? "No changes yet" : Short(item->m_logs.back().m_text, 34);
							d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + w * 0.52f, p.y + 10), Ui::Text3, change.c_str());
						}
						d->AddCircleFilled(ImVec2(p.x + w - 62, p.y + 18), 2.5f, item->m_watching ? Ui::Green : Ui::Text3);
						if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + w - 54, p.y + 12), item->m_watching ? Ui::Text2 : Ui::Text3, item->m_watching ? "Tracking" : "Paused");
						bool wat = item->m_watching;
						ImGui::SetCursorScreenPos(ImVec2(p.x + w - 28, p.y + 14));
						if (Ui::Switch("##watch", &wat)) m_store.Tracker()->SetWatching(item->m_id, wat);
						d->AddLine(ImVec2(p.x, p.y + 43), ImVec2(p.x + w, p.y + 43), IM_COL32(38, 42, 48, 140), 1.0f);
						ImGui::PopID();
						ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 44));
					}
				}
			}
			Ui::EndCard();
			if (current)
			{
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##profile");
				Ui::CardHeader("Selected profile", (Short(current->m_last.m_name.empty() ? current->m_id : current->m_last.m_name, 22) + "  /  " + current->m_id).c_str());
				{
					const S_Profile& prof = current->m_last;
					Ui::KeyValue("Display name", prof.m_name.empty() ? "-" : prof.m_name.c_str(), false);
					Ui::KeyValue("Username", prof.m_global.empty() ? "-" : prof.m_global.c_str(), true);
					Ui::KeyValue("Status", prof.m_status.empty() ? "-" : prof.m_status.c_str(), false);
					std::string game = prof.GameText();
					Ui::KeyValue("Activity", game.empty() ? "-" : game.c_str(), false);
					Ui::KeyValue("Servers", (FormatU64(prof.m_guilds.size()) + " mutual").c_str(), true);
					Ui::KeyValue("Last checked", Ago(current->m_checked).c_str(), true);
					if (!prof.m_bio.empty())
					{
						ImGui::Dummy(ImVec2(0, 3));
						if (g_font_small) ImGui::PushFont(g_font_small);
						ImGui::PushStyleColor(ImGuiCol_Text, Ui::Text2);
						ImGui::PushTextWrapPos(0.0f);
						ImGui::TextUnformatted(prof.m_bio.c_str());
						ImGui::PopTextWrapPos();
						ImGui::PopStyleColor();
						if (g_font_small) ImGui::PopFont();
					}
					ImGui::Dummy(ImVec2(0, 4));
					if (Ui::Button("Open profile", 100, Ui::ButtonSubtle, 26)) ShellExecuteA(nullptr, "open", ("https://discord.com/users/" + current->m_id).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
					ImGui::SameLine(0, 6);
					if (Ui::Button("Copy id", 76, Ui::ButtonSubtle, 26)) ImGui::SetClipboardText(current->m_id.c_str());
					ImGui::SameLine(0, 6);
					if (Ui::Button("Export log", 88, Ui::ButtonSubtle, 26)) ExportTrackLog(current->m_id);
					ImGui::SameLine(0, 6);
					if (Ui::Button("Remove", 74, Ui::ButtonDanger, 26))
					{
						m_store.Tracker()->Remove(current->m_id);
						m_log_tab.clear();
						m_track_saved.clear();
						m_store.Save();
					}
				}
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##changelog");
				Ui::CardHeader("Change log", (FormatU64(current->m_logs.size()) + " recorded events").c_str());
				if (current->m_logs.empty()) Ui::Empty("No changes recorded", "The profile is captured. New changes will show up here.");
				else
				{
					Ui::PushTableStyle();
					if (ImGui::BeginTable("##log_table", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit))
					{
						ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed, 78);
						ImGui::TableSetupColumn("Event", ImGuiTableColumnFlags_WidthFixed, 92);
						ImGui::TableSetupColumn("Details", ImGuiTableColumnFlags_WidthStretch);
						ImGui::TableHeadersRow();
						int shown = 0;
						for (int i = (int)current->m_logs.size() - 1; i >= 0 && shown < 14; i--, shown++)
						{
							const S_TrackLog& log = current->m_logs[i];
							ImGui::TableNextRow();
							ImGui::TableNextColumn(); Ui::Mono(TimeString(log.m_stamp).c_str(), Ui::Text3);
							ImGui::TableNextColumn();
							ImU32 kc = log.m_kind == "rpc" ? Ui::Green : (log.m_kind == "avatar" || log.m_kind == "banner") ? Ui::Blue : Ui::Accent;
							ImGui::PushStyleColor(ImGuiCol_Text, kc);
							if (g_font_small) ImGui::PushFont(g_font_small);
							ImGui::TextUnformatted(log.m_kind.c_str());
							if (g_font_small) ImGui::PopFont();
							ImGui::PopStyleColor();
							ImGui::TableNextColumn();
							if (g_font_small) ImGui::PushFont(g_font_small);
							ImGui::PushStyleColor(ImGuiCol_Text, Ui::Text2);
							ImGui::TextUnformatted(log.m_text.c_str());
							ImGui::PopStyleColor();
							if (g_font_small) ImGui::PopFont();
						}
						ImGui::EndTable();
					}
					Ui::PopTableStyle();
				}
				Ui::EndCard();
			}
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##polling");
			Ui::CardHeader("Polling", "");
			bool running = m_store.Tracker()->Running();
			if (Ui::Switch("##track_run", &running))
			{
				if (running) m_store.Tracker()->Start(); else m_store.Tracker()->Stop();
			}
			ImGui::SameLine();
			if (g_font_small) ImGui::PushFont(g_font_small);
			ImGui::TextUnformatted(running ? "Active" : "Paused");
			if (g_font_small) ImGui::PopFont();
			ImGui::Dummy(ImVec2(0, 6));
			Ui::FieldLabel("CHECK EVERY");
			ImGui::SetNextItemWidth(74);
			if (ImGui::InputInt("##track_interval", &m_track_interval, 0, 0))
			{
				if (m_track_interval < 5) m_track_interval = 5;
				if (m_track_interval > 120) m_track_interval = 120;
				m_store.Tracker()->SetInterval(m_track_interval);
				m_store.Save();
			}
			ImGui::SameLine();
			if (g_font_small) ImGui::PushFont(g_font_small);
			ImGui::TextUnformatted("sec");
			if (g_font_small) ImGui::PopFont();
			Ui::Tiny("Minimum 5 seconds. 15-30 seconds is enough for most profiles.");
			ImGui::Dummy(ImVec2(0, 4));
			if (Ui::Button(m_track_busy ? "Checking..." : "Check now", 104, Ui::ButtonSubtle, 26, m_track_busy))
			{
				m_track_busy = true;
				C_Tracker* tracker = m_store.Tracker();
				SpawnBackground([this, tracker]() { tracker->PollOnce(); m_track_busy = false; });
			}
			ImGui::Dummy(ImVec2(0, 4));
			Ui::KeyValue("Gateway", m_store.Tracker()->GatewayState().c_str(), true);
			Ui::KeyValue("Profiles", FormatU64(list.size()).c_str(), true);
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##change_hook");
			Ui::CardHeader("Change webhook", "");
			Ui::InputText("track_hook", m_hook_edit, sizeof(m_hook_edit), "https://discord.com/api/webhooks/...", 0, true);
			Ui::Tiny("Empty means changes stay in the app only.");
			ImGui::Dummy(ImVec2(0, 6));
			if (Ui::Button("Save webhook", 104, Ui::ButtonSubtle, 26))
			{
				m_store.Tracker()->Webhook()->SetUrl(m_hook_edit);
				m_store.Save();
				m_track_saved = "Webhook saved";
			}
			if (!m_track_saved.empty()) { Ui::Tiny(m_track_saved.c_str()); }
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##snapshot");
			Ui::CardHeader("Profile snapshot", "");
			if (current)
			{
				Ui::KeyValue("Display name", current->m_last.m_name.empty() ? "-" : current->m_last.m_name.c_str(), false);
				Ui::KeyValue("Username", current->m_last.m_global.empty() ? "-" : current->m_last.m_global.c_str(), true);
				Ui::KeyValue("Avatar", (current->m_avatars.empty() ? std::string("none") : FormatU64(current->m_avatars.size()) + " saved").c_str(), false);
				Ui::KeyValue("Banner", (current->m_banners.empty() ? std::string("none") : FormatU64(current->m_banners.size()) + " saved").c_str(), false);
				Ui::KeyValue("Last seen", Ago(current->m_last.m_stamp).c_str(), true);
			}
			else Ui::Tiny("Select a profile to see its snapshot.");
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiSnipe()
	{
		auto events = m_store.Snipe()->Events();
		int counts[7] = { 0, 0, 0, 0, 0, 0, 0 };
		for (auto& ev : events)
		{
			counts[0]++;
			if (ev.m_kind == "deleted") counts[1]++;
			else if (ev.m_kind == "edited") counts[2]++;
			else if (ev.m_kind == "ghost") counts[3]++;
			else if (ev.m_kind == "mention") counts[4]++;
			else if (ev.m_kind == "watchdog") counts[5]++;
			else if (ev.m_kind == "join") counts[6]++;
		}
		const char* labels[7] = { "All", "Deleted", "Edited", "Ghost pings", "Mentions", "Watchdog", "Joins" };
		float x = ImGui::GetCursorScreenPos().x;
		float chip_left = x;
		float y = ImGui::GetCursorScreenPos().y;
		for (int i = 0; i < 7; i++)
		{
			std::string text = std::string(labels[i]) + "  " + FormatU64(counts[i]);
			float cw = ImGui::CalcTextSize(text.c_str()).x + 22.0f;
			ImGui::SetCursorScreenPos(ImVec2(x, y));
			ImGui::PushID(800 + i);
			ImGui::InvisibleButton("##chip", ImVec2(cw, 24));
			bool hovered = ImGui::IsItemHovered();
			if (ImGui::IsItemClicked()) m_snipe_filter = i;
			bool active = m_snipe_filter == i;
			ImDrawList* d = ImGui::GetWindowDrawList();
			d->AddRectFilled(ImVec2(x, y), ImVec2(x + cw, y + 24), active ? Ui::AccentBg : (hovered ? Ui::Panel2 : Ui::Panel), 4.0f);
			d->AddRect(ImVec2(x, y), ImVec2(x + cw, y + 24), active ? Ui::Accent : Ui::Line, 4.0f);
			d->AddText(ImVec2(x + 10, y + 5), active ? Ui::Accent : Ui::Text2, text.c_str());
			ImGui::PopID();
			x += cw + 6.0f;
		}
		ImGui::SetCursorScreenPos(ImVec2(chip_left, y + 24));
		ImGui::Dummy(ImVec2(0, 10));
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##snipe_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##feed");
			Ui::CardHeader("Live feed", "Newest first  /  watch list = tracked users + you");
			ImGui::Dummy(ImVec2(0, 2));
			int shown = 0;
			for (int i = (int)events.size() - 1; i >= 0 && shown < 24; i--)
			{
				const S_SnipeEvent& ev = events[i];
				int kind = ev.m_kind == "deleted" ? 1 : ev.m_kind == "edited" ? 2 : ev.m_kind == "ghost" ? 3 : ev.m_kind == "mention" ? 4 : ev.m_kind == "watchdog" ? 5 : ev.m_kind == "join" ? 6 : 0;
				if (m_snipe_filter != 0 && kind != m_snipe_filter) continue;
				shown++;
				ImVec2 p = ImGui::GetCursorScreenPos();
				float w = ImGui::GetContentRegionAvail().x;
				ImDrawList* d = ImGui::GetWindowDrawList();
				ImGui::PushID(900 + i);
				ImGui::InvisibleButton("##event", ImVec2(w, 44));
				bool hovered = ImGui::IsItemHovered();
				if (hovered) d->AddRectFilled(p, ImVec2(p.x + w, p.y + 44), IM_COL32(25, 28, 33, 140), 3.0f);
				if (g_font_mono) d->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(p.x, p.y + 7), Ui::Text3, TimeString(ev.m_stamp).c_str());
				ImU32 kc = kind == 1 ? Ui::Red : kind == 2 ? Ui::Accent : kind == 3 ? IM_COL32(232, 146, 96, 255) : kind == 4 ? Ui::Blue : kind == 5 ? IM_COL32(178, 132, 220, 255) : Ui::Green;
				d->AddRectFilled(ImVec2(p.x + 64, p.y + 9), ImVec2(p.x + 132, p.y + 27), kind == 1 ? Ui::RedBg : IM_COL32(28, 31, 36, 255), 3.0f);
				if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 72, p.y + 12), kc, ev.m_kind.c_str());
				if (g_font_mono) d->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(p.x + 144, p.y + 7), Ui::Text3, Short(ev.m_channel, 18).c_str());
				if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 144, p.y + 24), Ui::Text2, Short(ev.m_text, 100).c_str());
				if (kind == 1 || kind == 2)
				{
					ImGui::SetCursorScreenPos(ImVec2(p.x + w - 112, p.y + 10));
					ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6, 2));
					if (ImGui::Button("Copy", ImVec2(48, 22))) ImGui::SetClipboardText(ev.m_text.c_str());
					ImGui::SameLine(0, 4);
					if (ImGui::Button("Resend", ImVec2(56, 22)) && !m_snipe_busy)
					{
						m_snipe_busy = true;
						std::string chan = ev.m_channel;
						std::shared_ptr<C_DiscordClient> client = ActionClient(m_snipe_account);
						std::string text = ev.m_text;
						std::thread([this, client, chan, text]() { client->SendText(chan, text, m_dump_status); m_snipe_busy = false; }).detach();
					}
					ImGui::PopStyleVar();
				}
				d->AddLine(ImVec2(p.x, p.y + 43), ImVec2(p.x + w, p.y + 43), IM_COL32(38, 42, 48, 140), 1.0f);
				ImGui::PopID();
			}
			if (shown == 0) Ui::Empty(events.empty() ? "Waiting for gateway events" : "No events match this filter", events.empty() ? "Start the Tracker once, then the feed fills automatically." : "Pick another filter above.");
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##capture");
			Ui::CardHeader("Capture", "");
			bool on = m_snipe_on;
			if (Ui::ToggleRow("snipe_on", "Capture enabled", "Master switch for the feed", &on))
			{
				m_snipe_on = on;
				m_store.Snipe()->SetOn(on);
				auto cfg = m_store.SnipeCfg(); cfg.m_on = on; m_store.SetSnipeCfg(cfg); m_store_dirty = true;
			}
			bool v = m_snipe_deleted;
			if (Ui::ToggleRow("snipe_del", "Deleted messages", "Keep the original content", &v)) { m_snipe_deleted = v; m_store.Snipe()->SetLogDeleted(v); auto c = m_store.SnipeCfg(); c.m_deleted = v; m_store.SetSnipeCfg(c); m_store_dirty = true; }
			v = m_snipe_edited;
			if (Ui::ToggleRow("snipe_edit", "Edited messages", "Show before and after", &v)) { m_snipe_edited = v; m_store.Snipe()->SetLogEdited(v); auto c = m_store.SnipeCfg(); c.m_edited = v; m_store.SetSnipeCfg(c); m_store_dirty = true; }
			v = m_snipe_ghost;
			if (Ui::ToggleRow("snipe_ghost", "Ghost pings", "Mentions that were removed", &v)) { m_snipe_ghost = v; m_store.Snipe()->SetLogGhost(v); auto c = m_store.SnipeCfg(); c.m_ghost = v; m_store.SetSnipeCfg(c); m_store_dirty = true; }
			v = m_snipe_mentions;
			if (Ui::ToggleRow("snipe_mention", "Mentions of me", "Any message that pings you", &v)) { m_snipe_mentions = v; m_store.Snipe()->SetLogMentions(v); auto c = m_store.SnipeCfg(); c.m_mentions = v; m_store.SetSnipeCfg(c); m_store_dirty = true; }
			v = m_snipe_watchdog;
			if (Ui::ToggleRow("snipe_watch", "Watchdog", "Roles, nick, timeout, ban, kick", &v)) { m_snipe_watchdog = v; m_store.Snipe()->SetLogWatchdog(v); auto c = m_store.SnipeCfg(); c.m_watchdog = v; m_store.SetSnipeCfg(c); m_store_dirty = true; }
			v = m_snipe_joins;
			if (Ui::ToggleRow("snipe_join", "Log joins", "Member join events", &v)) { m_snipe_joins = v; m_store.Snipe()->SetLogJoins(v); auto c = m_store.SnipeCfg(); c.m_joins = v; m_store.SetSnipeCfg(c); m_store_dirty = true; }
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##alert_hook");
			Ui::CardHeader("Alert webhook", "");
			if (Ui::InputText("snipe_hook", m_snipe_hook, sizeof(m_snipe_hook), "Webhook url for alerts", 0, true))
			{
				m_store.Snipe()->SetHook(m_snipe_hook);
				auto cfg = m_store.SnipeCfg(); cfg.m_hook = m_snipe_hook; m_store.SetSnipeCfg(cfg); m_store_dirty = true;
			}
			Ui::Tiny("Empty means alerts stay in the app only.");
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##resend");
			Ui::CardHeader("Resend as", "");
			DrawAccountPicker("##snipe_resend_account", m_snipe_account);
			ImGui::Dummy(ImVec2(0, 6));
			Ui::KeyValue("Cached messages", FormatU64(m_store.Snipe()->CachedCount()).c_str(), true);
			Ui::KeyValue("Feed state", m_snipe_on ? "capturing" : "paused", true);
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiSender()
	{
		const char* tabs[4] = { "Compose", "Poll", "Templates", "Channels" };
		Ui::TabBar("sender_tabs", tabs, 4, &m_ui_sender_tab);
		if (m_store.Logged() && !m_sender_auto_tried)
		{
			m_sender_auto_tried = true;
			RefreshSender();
		}
		auto& entries = m_store.Spammer()->Entries();
		if (m_store.Logged() && !m_sender_channels_auto_tried && !entries.empty())
		{
			m_sender_channels_auto_tried = true;
			bool need_favorites = false;
			for (size_t i = 0; i < entries.size(); i++)
			{
				if (entries[i].m_favorite && !entries[i].m_loaded)
				{
					need_favorites = true;
					break;
				}
			}
			if (need_favorites && !m_sender_loading_all)
				RefreshAllSenderChannels(true);
		}
		ImGui::Dummy(ImVec2(0, 12));
		size_t picked = m_store.Spammer()->PickedCount();
		if (entries.empty() && m_ui_sender_tab != 3)
		{
			Ui::Banner("Load servers first", "The sender cannot pick a target until the server and channel list is loaded. Open Channels, press Reload servers, then pick channels.", true);
			if (Ui::Button("Open Channels", 108, Ui::ButtonSubtle, 26))
			{
				m_ui_sender_tab = 3;
				m_ui_reset_scroll = true;
			}
			ImGui::Dummy(ImVec2(0, 10));
		}
		if (!entries.empty() && picked == 0 && !m_sender_loading_all && m_ui_sender_tab != 3)
		{
			Ui::Banner("No target channels", "The server list is loaded, but no channel is picked. Open Channels and tick at least one target before sending.", false);
			if (Ui::Button("Pick channels", 108, Ui::ButtonSubtle, 26))
			{
				m_ui_sender_tab = 3;
				m_ui_reset_scroll = true;
			}
			ImGui::Dummy(ImVec2(0, 10));
		}
		if (m_ui_sender_tab == 0)
		{
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
			if (ImGui::BeginTable("##sender_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
				ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::BeginCard("##compose");
				Ui::CardHeader("Message", "Targets and content");
				Ui::FieldLabel("SEND AS");
				{
					auto accounts = m_store.Accounts();
					auto selected = m_store.SenderAccounts();
					for (size_t i = 0; i < accounts.size(); i++)
					{
						bool on = selected.empty() ? accounts[i].m_id == m_store.MeId() : std::find(selected.begin(), selected.end(), accounts[i].m_id) != selected.end();
						ImGui::PushID((int)i + 1200);
						if (Ui::Check(accounts[i].m_name.c_str(), &on))
						{
							std::vector<std::string> next = selected;
							if (on) next.push_back(accounts[i].m_id);
							else next.erase(std::remove(next.begin(), next.end(), accounts[i].m_id), next.end());
							m_store.SetSenderAccounts(next);
							m_store_dirty = true;
						}
						ImGui::PopID();
						if (i + 1 < accounts.size()) ImGui::SameLine(0, 12);
					}
					if (accounts.empty()) Ui::Tiny("No accounts saved.");
				}
				ImGui::Dummy(ImVec2(0, 6));
				Ui::FieldLabel("TARGET CHANNELS");
				{
					int shown = 0;
					for (size_t e = 0; e < entries.size(); e++)
					{
						for (size_t c = 0; c < entries[e].m_channels.size() && c < entries[e].m_picked.size(); c++)
						{
							if (!entries[e].m_picked[c]) continue;
							std::string label = "# " + entries[e].m_channels[c].m_name;
							if (shown < 5)
							{
								ImGui::PushID((int)(e * 100 + c) + 1300);
								float w = ImGui::CalcTextSize(label.c_str()).x + 30.0f;
								ImVec2 p = ImGui::GetCursorScreenPos();
								ImGui::InvisibleButton("##target", ImVec2(w, 24));
								bool hovered = ImGui::IsItemHovered();
								if (ImGui::IsItemClicked() && c < entries[e].m_picked.size()) { entries[e].m_picked[c] = false; m_store_dirty = true; }
								ImDrawList* d = ImGui::GetWindowDrawList();
								d->AddRectFilled(p, ImVec2(p.x + w, p.y + 24), Ui::Panel2, 4.0f);
								d->AddRect(p, ImVec2(p.x + w, p.y + 24), hovered ? Ui::LineStrong : Ui::Line, 4.0f);
								d->AddText(ImVec2(p.x + 8, p.y + 5), Ui::Text2, label.c_str());
								d->AddText(ImVec2(p.x + w - 13, p.y + 4), hovered ? Ui::Red : Ui::Text3, "x");
								ImGui::PopID();
								ImGui::SameLine(0, 6);
								shown++;
							}
						}
					}
					if (picked == 0) Ui::Tiny("No channels picked. Open the Channels tab to choose.");
					else
					{
						if (picked > 5 && g_font_small) ImGui::TextDisabled("+%llu more", (unsigned long long)(picked - 5));
						ImGui::SameLine(0, 8);
						if (Ui::Button("Clear picks", 84, Ui::ButtonQuiet, 24)) m_store.Spammer()->ClearPicks();
					}
				}
				ImGui::Dummy(ImVec2(0, 9));
				{
					ImVec2 p = ImGui::GetCursorScreenPos();
					ImGui::PushStyleColor(ImGuiCol_FrameBg, Ui::Panel2);
					ImGui::PushStyleColor(ImGuiCol_Border, Ui::Line);
					ImGui::PushStyleColor(ImGuiCol_Text, Ui::Text);
					ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10, 8));
					ImGui::InputTextMultiline("##message_text", m_message_edit, sizeof(m_message_edit), ImVec2(-1, 112));
					ImGui::PopStyleVar();
					ImGui::PopStyleColor(3);
					if (m_message_edit[0] == 0 && g_font_small) ImGui::GetWindowDrawList()->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 10, p.y + 8), Ui::Text3, "Write a message...");
				}
				ImGui::Dummy(ImVec2(0, 8));
				{
					float w = ImGui::GetContentRegionAvail().x;
					Ui::InputText("send_path", m_file_edit, sizeof(m_file_edit), "Path by hand, Enter to add", w - 300, true);
					ImGui::SameLine(0, 6);
					if (Ui::Button("Add file", 78, Ui::ButtonSubtle, 26)) PickFilesViaDialog();
					ImGui::SameLine(0, 10);
					bool tts = m_send_tts;
					if (Ui::Switch("##send_tts", &tts)) m_send_tts = tts;
					ImGui::SameLine(0, 6);
					Ui::Tiny("TTS");
					if (!m_files.empty())
					{
						ImGui::Dummy(ImVec2(0, 2));
						for (size_t i = 0; i < m_files.size(); i++)
						{
							ImGui::PushID((int)i + 1400);
							if (g_font_small) ImGui::PushFont(g_font_small);
							ImGui::TextUnformatted(Short(m_files[i], 80).c_str());
							if (g_font_small) ImGui::PopFont();
							ImGui::SameLine();
							if (Ui::Button("x", 20, Ui::ButtonQuiet, 18)) { m_files.erase(m_files.begin() + i); ImGui::PopID(); break; }
							ImGui::PopID();
						}
					}
				}
				ImGui::Dummy(ImVec2(0, 5));
				Ui::Divider();
				{
					const char* fx_names[TextFx::FxCount] = { "No effect", "Ghost", "Bold", "Italic", "Mono", "Small caps", "Strikethrough", "Underline", "Zalgo", "Bold italic", "Wide", "Bubble", "Flipped", "Spoiler" };
					Ui::Combo("send_fx", &m_send_fx, fx_names, TextFx::Count(), 150);
					ImGui::SameLine(0, 8);
					ImGui::SetNextItemWidth(64);
					ImGui::InputInt("##send_zalgo", &m_send_zalgo, 0, 0);
					if (m_send_zalgo < 1) m_send_zalgo = 1;
					if (m_send_zalgo > 10) m_send_zalgo = 10;
					ImGui::SameLine(0, 8);
					if (Ui::Button("Apply effect", 92, Ui::ButtonSubtle, 26) && m_send_fx != 0)
					{
						std::string fx = TextFx::Apply(m_send_fx, m_message_edit, m_send_zalgo);
						strncpy_s(m_message_edit, fx.c_str(), sizeof(m_message_edit) - 1);
					}
					ImGui::SameLine(0, 8);
					Ui::Tiny("Effects transform the text in place.");
				}
				ImGui::Dummy(ImVec2(0, 12));
				{
					std::string label = "Send to " + FormatU64(picked);
					if (m_spam_busy)
					{
						Ui::Button(label.c_str(), 156, Ui::ButtonPrimary, 30, true);
						ImGui::SameLine(0, 10);
						Ui::Spinner(ImVec2(ImGui::GetCursorScreenPos().x + 8, ImGui::GetCursorScreenPos().y + 9), 7.0f);
						ImGui::SameLine(0, 22);
						if (g_font_mono) ImGui::TextDisabled("%d / %d", m_spam_done.load(), m_spam_total.load());
						ImGui::SameLine(0, 10);
						if (Ui::Button("Stop", 58, Ui::ButtonDanger, 26)) m_store.Spammer()->Cancel();
					}
					else if (Ui::Button(label.c_str(), 156, Ui::ButtonPrimary, 30, picked == 0)) SendSpam();
					if (!m_spam_error.empty()) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_spam_error.c_str()); }
				}
				Ui::EndCard();
				ImGui::TableNextColumn();
				ImGui::Dummy(ImVec2(16, 1));
				ImGui::TableNextColumn();
				Ui::BeginCard("##delivery");
				Ui::CardHeader("Delivery", "Repeat and spread sends");
				bool spam = m_spam_mode;
				if (Ui::ToggleRow("spam_mode", "Spam mode", "Repeat the message several times", &spam))
				{
					m_spam_mode = spam;
					m_store.SetSpam(m_spam_mode, m_spam_count, m_spam_delay, m_spam_numbers, m_spam_threads);
					m_store_dirty = true;
				}
				if (m_spam_mode)
				{
					float third = (ImGui::GetContentRegionAvail().x - 12.0f) / 3.0f;
					ImGui::BeginGroup(); Ui::FieldLabel("TIMES"); ImGui::SetNextItemWidth(third); ImGui::InputInt("##spam_count", &m_spam_count, 0, 0); ImGui::EndGroup();
					ImGui::SameLine(0, 6);
					ImGui::BeginGroup(); Ui::FieldLabel("DELAY MS"); ImGui::SetNextItemWidth(third); ImGui::InputInt("##spam_delay", &m_spam_delay, 0, 0); ImGui::EndGroup();
					ImGui::SameLine(0, 6);
					ImGui::BeginGroup(); Ui::FieldLabel("THREADS"); ImGui::SetNextItemWidth(third); ImGui::InputInt("##spam_threads", &m_spam_threads, 0, 0); ImGui::EndGroup();
					if (m_spam_count < 2) m_spam_count = 2; if (m_spam_count > 50) m_spam_count = 50;
					if (m_spam_delay < 50) m_spam_delay = 50; if (m_spam_delay > 10000) m_spam_delay = 10000;
					if (m_spam_threads < 1) m_spam_threads = 1; if (m_spam_threads > 4) m_spam_threads = 4;
					bool numbers = m_spam_numbers;
					if (Ui::Check("Number each message", &numbers)) m_spam_numbers = numbers;
					m_store.SetSpam(m_spam_mode, m_spam_count, m_spam_delay, m_spam_numbers, m_spam_threads);
				}
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##summary");
				Ui::CardHeader("Send summary", "");
				{
					float w = ImGui::GetContentRegionAvail().x;
					ImGui::BeginGroup(); ImGui::TextDisabled("CHANNELS"); if (g_font_title) { ImGui::PushFont(g_font_title); ImGui::TextUnformatted(FormatU64(picked).c_str()); ImGui::PopFont(); } ImGui::EndGroup();
					ImGui::SameLine(w * 0.5f);
					ImGui::BeginGroup(); ImGui::TextDisabled("MESSAGES"); if (g_font_title) { ImGui::PushFont(g_font_title); ImGui::TextUnformatted(FormatU64(picked * (m_spam_mode ? (size_t)m_spam_count : 1)).c_str()); ImGui::PopFont(); } ImGui::EndGroup();
				}
				Ui::Tiny(m_spam_mode ? "Sends are spread across the picked accounts." : "One message per picked channel.");
				ImGui::Dummy(ImVec2(0, 6));
				if (Ui::Button("Send now", 0, Ui::ButtonPrimary, 30, m_spam_busy || picked == 0)) SendSpam();
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##delete_mine");
				Ui::CardHeader("Delete my messages", "From picked channels");
				ImGui::SetNextItemWidth(64);
				ImGui::InputInt("##del_count", &m_sender_del_count, 0, 0);
				if (m_sender_del_count < 1) m_sender_del_count = 1;
				if (m_sender_del_count > 50) m_sender_del_count = 50;
				ImGui::SameLine(0, 6);
				if (g_font_small) ImGui::TextDisabled("last messages");
				ImGui::Dummy(ImVec2(0, 6));
				if (Ui::Button("Delete last", 0, Ui::ButtonDanger, 26, m_sdel_busy)) DeleteSenderMine();
				ImGui::Dummy(ImVec2(0, 6));
				if (Ui::Button("Delete last batch", 0, Ui::ButtonSubtle, 26, m_undel_busy)) DeleteLastBatch();
				if (m_sdel_busy) Ui::Tiny((FormatI32(m_sdel_done.load()) + " / " + FormatI32(m_sdel_total.load())).c_str());
				Ui::EndCard();
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
		}
		else if (m_ui_sender_tab == 1)
		{
			Ui::BeginCard("##poll");
			Ui::CardHeader("New poll", "Posted to the picked channels");
			Ui::FieldLabel("TEXT ABOVE POLL");
			Ui::InputText("poll_text", m_poll_text, sizeof(m_poll_text), "Optional text", 0);
			Ui::FieldLabel("QUESTION");
			Ui::InputText("poll_q", m_poll_q, sizeof(m_poll_q), "What should we ship next?", 0);
			Ui::FieldLabel("ANSWERS");
			for (int i = 0; i < m_poll_n && i < 10; i++)
			{
				ImGui::PushID(i + 1500);
				Ui::InputText("##answer", m_poll_a[i], sizeof(m_poll_a[i]), ("Answer " + FormatI32(i + 1)).c_str(), 0);
				ImGui::PopID();
			}
			ImGui::Dummy(ImVec2(0, 4));
			if (Ui::Button("+  Add answer", 108, Ui::ButtonSubtle, 26, m_poll_n >= 10)) m_poll_n++;
			ImGui::SameLine(0, 6);
			if (Ui::Button("-  Remove", 92, Ui::ButtonQuiet, 26, m_poll_n <= 2)) { memset(m_poll_a[m_poll_n - 1], 0, sizeof(m_poll_a[m_poll_n - 1])); m_poll_n--; }
			ImGui::SameLine(0, 8);
			if (g_font_small) ImGui::TextDisabled("%d / 10", m_poll_n);
			ImGui::Dummy(ImVec2(0, 8));
			Ui::FieldLabel("DURATION");
			ImGui::SetNextItemWidth(96);
			ImGui::InputInt("##poll_hours", &m_poll_hours, 0, 0);
			if (m_poll_hours < 1) m_poll_hours = 1;
			if (m_poll_hours > 768) m_poll_hours = 768;
			ImGui::SameLine(0, 6);
			if (g_font_small) ImGui::TextDisabled("hours");
			ImGui::SameLine(0, 16);
			bool multi = m_poll_multi;
			if (Ui::Switch("##poll_multi", &multi)) m_poll_multi = multi;
			ImGui::SameLine(0, 6);
			Ui::Tiny("Allow multiple answers");
			if (!m_poll_error.empty()) { Ui::Tiny(m_poll_error.c_str()); }
			ImGui::Dummy(ImVec2(0, 8));
			if (Ui::Button("Send poll to picked", 158, Ui::ButtonPrimary, 30, m_poll_busy || picked == 0)) SendPoll();
			Ui::EndCard();
		}
		else if (m_ui_sender_tab == 2)
		{
			Ui::BeginCard("##templates");
			Ui::CardHeader("Saved templates", "Send a saved message in one click");
			Ui::InputText("tpl_name", m_tpl_name, sizeof(m_tpl_name), "Name, empty for auto", 220);
			ImGui::SameLine(0, 8);
			if (Ui::Button("Save current text", 132, Ui::ButtonPrimary, 26))
			{
				m_tpl_error.clear();
				if (Trimmed(m_message_edit).empty()) m_tpl_error = "Empty text";
				else
				{
					std::string name = Trimmed(m_tpl_name);
					if (name.empty())
					{
						auto existing = m_store.Templates();
						for (int n = 1; n < 1000; n++)
						{
							std::string candidate = "Template " + FormatI32(n);
							bool taken = false;
							for (auto& t : existing) if (t.m_name == candidate) { taken = true; break; }
							if (!taken) { name = candidate; break; }
						}
					}
					if (m_store.AddTemplate(name, m_message_edit)) { memset(m_tpl_name, 0, sizeof(m_tpl_name)); m_store_dirty = true; }
					else m_tpl_error = "Bad name or duplicate";
				}
			}
			if (!m_tpl_error.empty()) Ui::Tiny(m_tpl_error.c_str());
			ImGui::Dummy(ImVec2(0, 6));
			auto templates = m_store.Templates();
			if (templates.empty()) Ui::Empty("No templates saved", "Write a message, name it and save it here.");
			for (size_t i = 0; i < templates.size(); i++)
			{
				ImVec2 p = ImGui::GetCursorScreenPos();
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::PushID((int)i + 1600);
				ImGui::InvisibleButton("##tpl", ImVec2(w, 46));
				ImDrawList* d = ImGui::GetWindowDrawList();
				d->AddLine(ImVec2(p.x, p.y + 45), ImVec2(p.x + w, p.y + 45), IM_COL32(38, 42, 48, 160), 1.0f);
				if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x, p.y + 6), Ui::Text, templates[i].m_name.c_str());
				if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x, p.y + 25), Ui::Text3, Short(templates[i].m_text, 74).c_str());
				ImGui::SetCursorScreenPos(ImVec2(p.x + w - 118, p.y + 10));
				if (Ui::Button("Send", 52, Ui::ButtonSubtle, 24, picked == 0)) SendSpamWith(templates[i].m_text);
				ImGui::SameLine(0, 4);
				if (Ui::Button("Delete", 58, Ui::ButtonQuiet, 24)) { m_store.RemoveTemplate(i); m_store_dirty = true; ImGui::PopID(); break; }
				ImGui::PopID();
				ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 46));
			}
			Ui::EndCard();
		}
		else
		{
			Ui::BeginCard("##channels");
			Ui::CardHeader("Servers and channels", "Loaded from the selected account");
			if (Ui::Button("Reload servers", 108, Ui::ButtonSubtle, 26)) RefreshSender();
			ImGui::SameLine(0, 6);
			if (Ui::Button(m_sender_loading_all ? "Loading..." : "Load all channels", 132, Ui::ButtonSubtle, 26, m_sender_loading_all)) RefreshAllSenderChannels();
			Ui::Tiny("Only starred servers load automatically. Use Load all channels for the rest.");
			ImGui::Dummy(ImVec2(0, 8));
			if (!m_spam_error.empty())
			{
				bool bad = m_spam_error.find("Channels:") != 0 && m_spam_error.find("Loading") != 0;
				Ui::Banner(m_sender_loading_all ? "Loading channels" : "Sender status", m_spam_error.c_str(), bad);
				ImGui::Dummy(ImVec2(0, 8));
			}
			if (entries.empty()) Ui::Empty("No servers loaded", "Press Reload servers to fetch the guild list.");
			for (size_t i = 0; i < entries.size(); i++)
			{
				S_GuildEntry& entry = entries[i];
				ImVec2 p = ImGui::GetCursorScreenPos();
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::PushID((int)i + 1700);
				ImGui::InvisibleButton("##guild", ImVec2(w, 34));
				if (ImGui::IsItemClicked()) entry.m_open = !entry.m_open;
				ImDrawList* d = ImGui::GetWindowDrawList();
				d->AddLine(ImVec2(p.x, p.y + 33), ImVec2(p.x + w, p.y + 33), Ui::Line, 1.0f);
				Ui::Icon(d, entry.m_open ? Ui::IconChevronDown : Ui::IconChevronRight, ImVec2(p.x, p.y + 11), 11.0f, Ui::Text3);
				if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + 20, p.y + 9), Ui::Text, entry.m_guild.m_name.c_str());
				if (g_font_small) { std::string meta = FormatU64(entry.m_channels.size()) + " channels"; d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + w - 90, p.y + 11), Ui::Text3, meta.c_str()); }
				ImGui::SetCursorScreenPos(ImVec2(p.x + w - 24, p.y + 5));
				if (Ui::IconButton("##star", entry.m_favorite ? Ui::IconCheck : Ui::IconSpark, 24, 12, entry.m_favorite ? "Unfavorite" : "Favorite")) { m_store.Spammer()->SetFavorite(entry.m_guild.m_id, !entry.m_favorite); m_store.Save(); }
				ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 34));
				if (!entry.m_open) { ImGui::PopID(); continue; }
				ImGui::SetCursorScreenPos(ImVec2(p.x + 20, p.y + 34));
				if (!entry.m_error.empty()) Ui::Tiny(entry.m_error.c_str());
				if (!entry.m_loaded) { if (Ui::Button("Load channels", 108, Ui::ButtonSubtle, 24)) RefreshSenderChannels(i); }
				else
				{
					for (size_t k = 0; k < entry.m_channels.size(); k++)
					{
						bool on = k < entry.m_picked.size() ? entry.m_picked[k] : false;
						ImGui::SetCursorScreenPos(ImVec2(p.x + 20, ImGui::GetCursorScreenPos().y));
						ImGui::PushID((int)k + 1800);
						std::string label = "#" + entry.m_channels[k].m_name + "  " + C_DiscordClient::KindLabel(entry.m_channels[k].m_kind);
						if (Ui::Check(label.c_str(), &on)) { entry.m_picked[k] = on; m_store_dirty = true; }
						ImGui::PopID();
					}
					if (entry.m_channels.empty()) Ui::Tiny("No text channels.");
				}
				ImGui::Dummy(ImVec2(0, 0));
				ImGui::PopID();
			}
			Ui::EndCard();
		}
	}
	void C_App::DrawUiAuto()
	{
		const char* tabs[5] = { "Overview", "Provider", "Behavior", "Delivery", "Activity" };
		Ui::TabBar("auto_tabs", tabs, 5, &m_ui_auto_tab);
		ImGui::Dummy(ImVec2(0, 12));
		if (m_ui_auto_tab == 0) DrawUiAutoOverview();
		else if (m_ui_auto_tab == 1) DrawUiAutoProvider();
		else if (m_ui_auto_tab == 2) DrawUiAutoBehavior();
		else if (m_ui_auto_tab == 3) DrawUiAutoDelivery();
		else DrawUiAutoActivity();
	}

	void C_App::DrawUiAutoOverview()
	{
		C_Responder* rsp = m_store.Responder();
		C_Auto* automatic = m_store.Auto();
		auto targets = automatic->All();
		auto providers = rsp->Llm().Providers();
		auto usage = rsp->Llm().Usage();
		auto logs = rsp->Logs();
		u64 replies = 0;
		for (auto& log : logs) if (log.m_kind == "reply") replies++;
		float full = ImGui::GetContentRegionAvail().x;
		float gap = 10.0f;
		float stat_w = (full - gap * 3.0f) / 4.0f;
		ImVec2 sp = ImGui::GetCursorScreenPos();
		ImDrawList* sd = ImGui::GetWindowDrawList();
		const char* labels[4] = { "STATE", "WATCHED CHANNELS", "REPLY TARGETS", "REPLIES TODAY" };
		std::string values[4] = { rsp->Running() ? "Running" : "Stopped", FormatU64(rsp->WatchCount()), FormatU64(targets.size()), FormatU64(replies) };
		u64 rsp_models = rsp->Llm().EnabledCount();
			std::string subs[4] = { rsp->Running() ? "Polling every " + FormatI32(rsp->Interval()) + " sec" : "Start it from Delivery", FormatU64(rsp_models) + (rsp_models == 1 ? " model enabled" : " models enabled"), "Watching new messages", FormatU64(usage.m_day_ok) + " model calls today" };
		ImU32 dots[4] = { rsp->Running() ? Ui::Green : Ui::Text3, Ui::Blue, Ui::Accent, Ui::Green };
		for (int i = 0; i < 4; i++)
		{
			ImVec2 p = ImVec2(sp.x + (stat_w + gap) * i, sp.y);
			sd->AddRectFilled(p, ImVec2(p.x + stat_w, p.y + 72), Ui::Panel, 6.0f);
			sd->AddRect(p, ImVec2(p.x + stat_w, p.y + 72), Ui::Line, 6.0f);
			DrawStat(p, stat_w, labels[i], values[i], subs[i], dots[i]);
		}
		ImGui::Dummy(ImVec2(0, 84));
		if (FlatChannels().empty())
		{
			Ui::Banner("No channels loaded", "Load servers and channels in Sender before starting the responder, otherwise there is nothing to watch.", true);
			if (Ui::Button("Open Sender - Channels", 168, Ui::ButtonSubtle, 26))
			{
				m_tab = 3;
				m_ui_sender_tab = 3;
				m_ui_reset_scroll = true;
			}
			ImGui::Dummy(ImVec2(0, 10));
		}
		if (providers.empty())
		{
			Ui::Banner("No LLM provider", "Add a provider and enable at least one model on the Provider tab.", true);
			ImGui::Dummy(ImVec2(0, 10));
		}
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##auto_overview_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##pipeline");
			Ui::CardHeader("Reply pipeline", "What happens before a reply is posted");
			const char* stages[5] = { "Incoming message", "Trigger check", "Model call", "Judge review", "Posted reply" };
			std::string stage_meta[5] = { FormatU64(rsp->WatchCount()) + " watched channels", rsp->MentionMe() ? "mentions and replies on" : "mentions off", rsp->Llm().EnabledNames(), rsp->JudgeOn() ? (Trimmed(m_rsp_judge_model).empty() ? "rotation model" : m_rsp_judge_model) : "off", FormatU64(replies) + " sent in this session" };
			ImU32 stage_color[5] = { Ui::Blue, rsp->Running() ? Ui::Green : Ui::Text3, providers.empty() ? Ui::Red : Ui::Green, rsp->JudgeOn() ? Ui::Accent : Ui::Text3, Ui::Green };
			for (int i = 0; i < 5; i++)
			{
				ImVec2 p = ImGui::GetCursorScreenPos();
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::InvisibleButton(("##stage" + FormatI32(i)).c_str(), ImVec2(w, 40));
				ImDrawList* d = ImGui::GetWindowDrawList();
				if (i) d->AddLine(ImVec2(p.x, p.y), ImVec2(p.x + w, p.y), IM_COL32(38, 42, 48, 150), 1.0f);
				d->AddCircleFilled(ImVec2(p.x + 7, p.y + 18), 3.0f, stage_color[i]);
				if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + 20, p.y + 8), Ui::Text, stages[i]);
				if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 20, p.y + 24), Ui::Text3, Short(stage_meta[i], 60).c_str());
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##targets");
			Ui::CardHeader("Reply targets", "People whose new messages are answered");
			float add_w = ImGui::GetContentRegionAvail().x;
			Ui::InputText("auto_target_id", m_auto_id_edit, sizeof(m_auto_id_edit), "User id, like 123456789", add_w - 200);
			ImGui::SameLine(0, 6);
			if (Ui::Button("Add target", 80, Ui::ButtonSubtle, 26))
			{
				m_auto_error.clear();
				std::string error;
				if (!automatic->AddTarget(Trimmed(m_auto_id_edit), error)) m_auto_error = error;
				else { memset(m_auto_id_edit, 0, sizeof(m_auto_id_edit)); m_store.Save(); }
			}
			ImGui::SameLine(0, 6);
			if (Ui::Button("All members", 104, Ui::ButtonSubtle, 26))
			{
				m_auto_error.clear();
				std::string error;
				if (!automatic->AddTarget("*", error)) m_auto_error = error;
				else { m_auto_tab = "*"; m_store.Save(); }
			}
			if (!m_auto_error.empty()) Ui::Tiny(m_auto_error.c_str());
			ImGui::Dummy(ImVec2(0, 6));
			if (targets.empty()) Ui::Empty("No reply targets", "Paste a user id above to start watching them.");
			for (size_t i = 0; i < targets.size(); i++)
			{
				S_AutoTarget* item = targets[i];
				ImVec2 p = ImGui::GetCursorScreenPos();
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::PushID((int)i + 2100);
				ImGui::InvisibleButton("##target", ImVec2(w, 42));
				if (ImGui::IsItemClicked()) { m_auto_tab = item->m_id; m_ui_auto_tab = 2; m_ui_reset_scroll = true; }
				ImDrawList* d = ImGui::GetWindowDrawList();
				d->AddLine(ImVec2(p.x, p.y + 41), ImVec2(p.x + w, p.y + 41), Ui::Line, 1.0f);
				if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x, p.y + 6), Ui::Text, item->m_name.empty() ? item->m_id.c_str() : item->m_name.c_str());
				if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x, p.y + 23), Ui::Text3, item->m_id.c_str());
				if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + w - 190, p.y + 14), Ui::Text3, (FormatU64(item->m_replies.size()) + " replies  /  " + FormatU64(item->m_emojis.size()) + " reactions").c_str());
				ImGui::SetCursorScreenPos(ImVec2(p.x + w - 48, p.y + 12));
				bool on = item->m_on;
				if (Ui::Switch("##on", &on)) { automatic->SetTargetOn(item->m_id, on); m_store.Save(); }
				ImGui::PopID();
				ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 42));
			}
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##active_provider");
			Ui::CardHeader("Active provider", "");
			{
				auto active = providers.empty() ? S_LlmProvider() : providers[(size_t)rsp->Llm().ActiveProvider()];
				ImVec2 p = ImGui::GetCursorScreenPos();
				ImDrawList* d = ImGui::GetWindowDrawList();
				d->AddRectFilled(p, ImVec2(p.x + 34, p.y + 34), Ui::AccentBg, 6.0f);
				d->AddRect(p, ImVec2(p.x + 34, p.y + 34), IM_COL32(87, 65, 34, 255), 6.0f);
				std::string glyph = active.m_name.empty() ? "?" : active.m_name.substr(0, 2);
				for (char& c : glyph) c = (char)toupper((unsigned char)c);
				if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + 8, p.y + 10), Ui::Accent, glyph.c_str());
				if (g_font_section) d->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + 44, p.y + 1), Ui::Text, active.m_name.empty() ? "No provider" : active.m_name.c_str());
				if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 44, p.y + 19), Ui::Text3, Short(active.m_base, 34).c_str());
				ImGui::Dummy(ImVec2(0, 40));
				Ui::KeyValue("Models", FormatU64(rsp->Llm().EnabledCount()).c_str(), true);
				Ui::KeyValue("Format", active.m_format == 0 ? "Chat completions" : "Anthropic messages");
				Ui::KeyValue("Calls today", (FormatU64(usage.m_day_ok) + " ok / " + FormatU64(usage.m_day_err) + " err").c_str(), true);
				ImGui::Dummy(ImVec2(0, 6));
				if (Ui::Button("Open provider", 0, Ui::ButtonSubtle, 26)) { m_ui_auto_tab = 1; m_ui_reset_scroll = true; }
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##run_window");
			Ui::CardHeader("Run window", "");
			Ui::KeyValue("Every", (FormatI32(rsp->Interval()) + " sec").c_str(), true);
			Ui::KeyValue("Cooldown", (FormatI32(rsp->Cooldown()) + " sec").c_str(), true);
			Ui::KeyValue("Delay max", (FormatI32(rsp->Delay()) + " sec").c_str(), true);
			Ui::KeyValue("Context", (FormatI32(rsp->Context()) + " msgs").c_str(), true);
			Ui::KeyValue("Read delay", rsp->ReadDelay() ? "on" : "off");
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##auto_channels");
			Ui::CardHeader("Channels", "");
			{
				auto watched = rsp->WatchedChannels();
				if (watched.empty()) Ui::Tiny("No channels watched. Pick channels in Delivery.");
				int shown = 0;
				for (size_t i = 0; i < watched.size() && shown < 6; i++, shown++)
				{
					std::string label = "# " + watched[i].m_name;
					Ui::Pill(label.c_str(), Ui::PillNeutral);
					if (shown % 2 == 0) ImGui::SameLine(0, 6);
				}
				if (watched.size() > 6) { ImGui::SameLine(0, 6); Ui::Tiny(("+" + FormatU64(watched.size() - 6) + " more").c_str()); }
			}
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiAutoProvider()
	{
		C_Responder* rsp = m_store.Responder();
		C_Llm& llm = rsp->Llm();
		auto usage = llm.Usage();
		auto providers = llm.Providers();
		if (providers.empty()) llm.AddProvider("");
		providers = llm.Providers();
		if (m_rsp_provider < 0 || (size_t)m_rsp_provider >= providers.size()) m_rsp_provider = 0;
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##auto_provider_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##providers");
			Ui::CardHeader("Providers", "Saved once, switched any time");
			{
				std::vector<std::string> labels;
				std::vector<const char*> items;
				for (size_t i = 0; i < providers.size(); i++) labels.push_back(providers[i].m_name + "  (" + FormatU64(providers[i].m_models.size()) + (providers[i].m_models.size() == 1 ? " model)##prov" : " models)##prov") + FormatU64(i));
				for (auto& label : labels) items.push_back(label.c_str());
				float w = ImGui::GetContentRegionAvail().x;
				int before = m_rsp_provider;
				Ui::Combo("provider_pick", &m_rsp_provider, items.data(), (int)items.size(), w - 214);
				if (m_rsp_provider != before)
				{
					llm.SetActiveProvider((size_t)m_rsp_provider);
					SyncRspProvider();
					m_rsp_test.clear();
					m_rsp_found.clear();
					m_rsp_fetch_error.clear();
					m_store_dirty = true;
				}
				ImGui::SameLine(0, 6);
				if (Ui::Button("New", 54, Ui::ButtonSubtle, 26))
				{
					int index = llm.AddProvider("");
					llm.SetActiveProvider((size_t)index);
					SyncRspProvider();
					m_store_dirty = true;
				}
				ImGui::SameLine(0, 4);
				if (Ui::Button("Copy", 54, Ui::ButtonSubtle, 26))
				{
					int index = llm.DuplicateProvider((size_t)m_rsp_provider);
					llm.SetActiveProvider((size_t)index);
					SyncRspProvider();
					m_store_dirty = true;
				}
				ImGui::SameLine(0, 4);
				if (Ui::Button("Delete", 60, Ui::ButtonQuiet, 26, providers.size() <= 1))
				{
					llm.RemoveProvider((size_t)m_rsp_provider);
					SyncRspProvider();
					m_store_dirty = true;
				}
			}
			ImGui::Dummy(ImVec2(0, 10));
			Ui::Divider();
			ImGui::Dummy(ImVec2(0, 4));
			Ui::FieldLabel("PROVIDER NAME");
			if (Ui::InputText("prov_name", m_rsp_provider_name, sizeof(m_rsp_provider_name), "Provider name", 300))
			{
				llm.RenameProvider((size_t)m_rsp_provider, m_rsp_provider_name);
				m_store_dirty = true;
			}
			ImGui::SameLine(0, 8);
			Ui::Pill("Active", Ui::PillAmber);
			Ui::FieldLabel("BASE URL");
			if (Ui::InputText("prov_base", m_rsp_base, sizeof(m_rsp_base), "https://inference.example.com/v1", 0, true))
			{
				llm.SetBase(m_rsp_base);
				m_store_dirty = true;
			}
			Ui::Tiny("Include the API version. The tool appends /chat/completions or /v1/messages.");
			ImGui::Dummy(ImVec2(0, 6));
			Ui::FieldLabel("API FORMAT");
			{
				const char* formats[2] = { "Chat completions", "Anthropic messages" };
				int before_format = m_rsp_format;
				Ui::TabBar("prov_format", formats, 2, &m_rsp_format);
				if (before_format != m_rsp_format) { llm.SetFormat(m_rsp_format); m_store_dirty = true; }
			}
			ImGui::Dummy(ImVec2(0, 6));
			Ui::FieldLabel("API KEY");
			if (Ui::Password("prov_key", m_rsp_key, sizeof(m_rsp_key), "API key", &m_rsp_show_key, 0))
			{
				llm.SetKey(m_rsp_key);
				m_store_dirty = true;
			}
			ImGui::Dummy(ImVec2(0, 7));
			if (Ui::Button(m_rsp_test_busy ? "Testing..." : "Test connection", 132, Ui::ButtonSubtle, 28, m_rsp_test_busy))
			{
				m_rsp_test_busy = true;
				m_rsp_test.clear();
				C_Llm* target = &llm;
				std::thread([this, target]() {
					std::string status;
					target->Test(status);
					m_rsp_test = status;
					m_rsp_test_busy = false;
				}).detach();
			}
			if (!m_rsp_test.empty())
			{
				ImGui::SameLine(0, 10);
				bool good = m_rsp_test.rfind("OK ", 0) == 0;
				ImGui::PushStyleColor(ImGuiCol_Text, good ? Ui::Green : Ui::Red);
				ImGui::TextUnformatted(m_rsp_test.c_str());
				ImGui::PopStyleColor();
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##models");
			Ui::CardHeader("Models", "Replies rotate through enabled models of this provider");
			auto models = llm.Models();
			for (size_t i = 0; i < models.size(); i++)
			{
				ImGui::PushID((int)i + 2300);
				float w = ImGui::GetContentRegionAvail().x;
				if (g_font_mono) ImGui::PushFont(g_font_mono);
				ImGui::TextUnformatted(Short(models[i].m_name, 52).c_str());
				if (g_font_mono) ImGui::PopFont();
				ImGui::SameLine(w - 46);
				bool on = models[i].m_on;
				if (Ui::Switch("##on", &on)) { llm.SetModelOn(i, on); m_store_dirty = true; }
				ImGui::SameLine(w - 18);
				if (Ui::Button("x", 18, Ui::ButtonQuiet, 18)) { llm.RemoveModel(i); m_store_dirty = true; ImGui::PopID(); break; }
				ImGui::PopID();
			}
			if (models.empty()) Ui::Tiny("No models yet. Add one below or fetch the list.");
			ImGui::Dummy(ImVec2(0, 6));
			Ui::InputText("prov_model", m_rsp_model, sizeof(m_rsp_model), "Model name or id, Enter to add", ImGui::GetContentRegionAvail().x - 218, true);
			ImGui::SameLine(0, 6);
			bool add_model = Ui::Button("Add model", 82, Ui::ButtonSubtle, 26);
			ImGui::SameLine(0, 6);
			if (Ui::Button(m_rsp_fetch_busy ? "Fetching..." : "Fetch list", 92, Ui::ButtonSubtle, 26, m_rsp_fetch_busy))
			{
				m_rsp_fetch_busy = true;
				m_rsp_fetch_error.clear();
				m_rsp_found.clear();
				C_Llm* target = &llm;
				std::thread([this, target]() {
					std::vector<std::string> found;
					std::string error;
					if (target->FetchModels(found, error)) m_rsp_found = found;
					else m_rsp_fetch_error = error;
					m_rsp_fetch_busy = false;
				}).detach();
			}
			if (add_model && !Trimmed(m_rsp_model).empty() && llm.AddModel(m_rsp_model) >= 0)
			{
				memset(m_rsp_model, 0, sizeof(m_rsp_model));
				m_store_dirty = true;
			}
			if (!m_rsp_fetch_error.empty()) { ImGui::PushStyleColor(ImGuiCol_Text, Ui::Red); ImGui::TextUnformatted(m_rsp_fetch_error.c_str()); ImGui::PopStyleColor(); }
			if (!m_rsp_found.empty())
			{
				Ui::Tiny(("Found " + FormatU64(m_rsp_found.size()) + ". Click a model to add it.").c_str());
				int shown = 0;
				for (size_t i = 0; i < m_rsp_found.size() && shown < 12; i++)
				{
					if (shown % 3 != 0) ImGui::SameLine(0, 4);
					if (Ui::Button(m_rsp_found[i].c_str(), 0, Ui::ButtonQuiet, 22)) { if (llm.AddModel(m_rsp_found[i]) >= 0) m_store_dirty = true; }
					shown++;
				}
			}
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##rotation");
			Ui::CardHeader("Rotation", "");
			{
				auto models = llm.Models();
				if (g_font_small) ImGui::TextColored(ImVec4(0.435f, 0.463f, 0.502f, 1.0f), "ENABLED MODELS");
				ImGui::Dummy(ImVec2(0, 2));
				int shown = 0;
				for (size_t i = 0; i < models.size(); i++)
				{
					if (!models[i].m_on) continue;
					Ui::Pill(models[i].m_name.c_str(), shown == 0 ? Ui::PillGreen : Ui::PillNeutral);
					if (shown % 2 == 0) ImGui::SameLine(0, 5);
					shown++;
					if (shown >= 8) break;
				}
				if (llm.EnabledCount() == 0) Ui::Tiny("No enabled models.");
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##usage");
			Ui::CardHeader("Usage today", "");
			Ui::KeyValue("Requests", FormatU64(usage.m_day_ok + usage.m_day_err).c_str(), true);
			Ui::KeyValue("Succeeded", FormatU64(usage.m_day_ok).c_str(), true);
			Ui::KeyValue("Failed", FormatU64(usage.m_day_err).c_str(), true);
			Ui::KeyValue("Characters", FormatU64(usage.m_chars).c_str(), true);
			ImGui::Dummy(ImVec2(0, 6));
			if (Ui::Button("Reset counters", 0, Ui::ButtonQuiet, 24)) llm.UsageReset();
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##provider_notes");
			Ui::CardHeader("Provider notes", "");
			Ui::HelpText("Test the connection after changing the base URL or format. A failed test does not disable the provider.");
			Ui::HelpText("Models are tried in rotation. Disable the ones that rate limit or answer badly.");
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}

	void C_App::DrawUiAutoBehavior()
	{
		C_Responder* rsp = m_store.Responder();
		C_Auto* automatic = m_store.Auto();
		auto targets = automatic->All();
		if (!targets.empty())
		{
			if (m_auto_tab.empty() || !automatic->Find(m_auto_tab)) m_auto_tab = targets[0]->m_id;
			S_AutoTarget* current = automatic->Find(m_auto_tab);
			if (!current) current = targets[0];
			Ui::BeginCard("##target_rules");
			Ui::CardHeader("Target rules", "Replies, keywords and reactions for one person");
			{
				std::vector<std::string> labels;
				std::vector<const char*> items;
				for (size_t i = 0; i < targets.size(); i++) labels.push_back((targets[i]->m_name.empty() ? targets[i]->m_id : targets[i]->m_name) + "##target" + FormatU64(i));
				for (auto& label : labels) items.push_back(label.c_str());
				int index = 0;
				for (size_t i = 0; i < targets.size(); i++) if (targets[i]->m_id == m_auto_tab) { index = (int)i; break; }
				int before = index;
				Ui::Combo("behavior_target", &index, items.data(), (int)items.size(), 280);
				if (index != before) { m_auto_tab = targets[(size_t)index]->m_id; current = targets[(size_t)index]; }
				ImGui::SameLine(0, 10);
				if (g_font_small) ImGui::TextDisabled("%s / %s / %s", (FormatU64(current->m_replies.size()) + " saved").c_str(), (FormatU64(current->m_keywords.size()) + " keywords").c_str(), (FormatU64(current->m_emojis.size()) + " reactions").c_str());
				ImGui::SameLine(0, 12);
				if (Ui::Button("Remove target", 108, Ui::ButtonQuiet, 26))
				{
					automatic->RemoveTarget(current->m_id);
					m_auto_tab.clear();
					m_store.Save();
					Ui::EndCard();
					return;
				}
			}
			ImGui::Dummy(ImVec2(0, 4));
			{
				bool enabled = current->m_on;
				if (Ui::ToggleRow("tgt_enabled", "Enabled", "Watch for new messages", &enabled)) { automatic->SetTargetOn(current->m_id, enabled); m_store.Save(); }
				bool reply = current->m_reply_on;
				if (Ui::ToggleRow("tgt_reply", "Auto reply", "Answer with one of the saved texts", &reply)) { automatic->SetReplyOn(current->m_id, reply); m_store.Save(); }
			}
			ImGui::Dummy(ImVec2(0, 6));
			Ui::Divider();
			ImGui::Dummy(ImVec2(0, 6));
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
			if (ImGui::BeginTable("##target_columns", 5, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("replies", ImGuiTableColumnFlags_WidthStretch, 1.15f);
				ImGui::TableSetupColumn("gap1", ImGuiTableColumnFlags_WidthFixed, 12.0f);
				ImGui::TableSetupColumn("keywords", ImGuiTableColumnFlags_WidthStretch, 0.85f);
				ImGui::TableSetupColumn("gap2", ImGuiTableColumnFlags_WidthFixed, 12.0f);
				ImGui::TableSetupColumn("reactions", ImGuiTableColumnFlags_WidthStretch, 0.85f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				if (g_font_small) ImGui::TextDisabled("SAVED REPLIES");
				Ui::InputText("tgt_reply_text", m_auto_reply_edit, sizeof(m_auto_reply_edit), "Reply text, Enter to add", ImGui::GetContentRegionAvail().x - 66);
				ImGui::SameLine(0, 4);
				if (Ui::Button("Add", 58, Ui::ButtonSubtle, 26) && !Trimmed(m_auto_reply_edit).empty())
				{
					if (automatic->AddReply(current->m_id, m_auto_reply_edit)) { memset(m_auto_reply_edit, 0, sizeof(m_auto_reply_edit)); m_store.Save(); }
				}
				ImGui::Dummy(ImVec2(0, 4));
				if (current->m_replies.empty()) Ui::Tiny("No replies yet. They are picked at random.");
				for (size_t i = 0; i < current->m_replies.size(); i++)
				{
					ImGui::PushID((int)i + 2500);
					float w = ImGui::GetContentRegionAvail().x;
					ImVec2 p = ImGui::GetCursorScreenPos();
					ImGui::InvisibleButton("##reply", ImVec2(w, 32));
					ImDrawList* d = ImGui::GetWindowDrawList();
					d->AddLine(ImVec2(p.x, p.y + 31), ImVec2(p.x + w, p.y + 31), Ui::Line, 1.0f);
					if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x, p.y + 9), Ui::Text, Short(current->m_replies[i], 44).c_str());
					ImGui::SetCursorScreenPos(ImVec2(p.x + w - 20, p.y + 6));
					if (Ui::Button("x", 18, Ui::ButtonQuiet, 20)) { automatic->RemoveReply(current->m_id, i); m_store.Save(); ImGui::PopID(); break; }
					ImGui::PopID();
					ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 32));
				}
				ImGui::TableNextColumn();
				ImGui::Dummy(ImVec2(12, 1));
				ImGui::TableNextColumn();
				if (g_font_small) ImGui::TextDisabled("KEYWORDS");
				Ui::InputText("tgt_keyword", m_auto_keyword_edit, sizeof(m_auto_keyword_edit), "Keyword", ImGui::GetContentRegionAvail().x - 66);
				ImGui::SameLine(0, 4);
				if (Ui::Button("Add", 58, Ui::ButtonSubtle, 26) && !Trimmed(m_auto_keyword_edit).empty())
				{
					if (automatic->AddKeyword(current->m_id, m_auto_keyword_edit)) { memset(m_auto_keyword_edit, 0, sizeof(m_auto_keyword_edit)); m_store.Save(); }
				}
				ImGui::Dummy(ImVec2(0, 4));
				if (current->m_keywords.empty()) Ui::Tiny("No keywords. Every message triggers a reply.");
				for (size_t i = 0; i < current->m_keywords.size(); i++)
				{
					ImGui::PushID((int)i + 2600);
					if (Ui::Button((current->m_keywords[i] + "  x").c_str(), 0, Ui::ButtonQuiet, 22)) { automatic->RemoveKeyword(current->m_id, i); m_store.Save(); ImGui::PopID(); break; }
					if (i % 3 != 2) ImGui::SameLine(0, 4);
					ImGui::PopID();
				}
				if (!current->m_keywords.empty()) Ui::Tiny("Click a keyword to remove it.");
				ImGui::TableNextColumn();
				ImGui::Dummy(ImVec2(12, 1));
				ImGui::TableNextColumn();
				if (g_font_small) ImGui::TextDisabled("REACTIONS");
				bool react = current->m_react_on;
				if (Ui::Switch("tgt_react", &react)) { automatic->SetReactOn(current->m_id, react); m_store.Save(); }
				ImGui::SameLine(0, 6);
				if (g_font_small) ImGui::TextDisabled("Auto react");
				ImGui::Dummy(ImVec2(0, 2));
				Ui::InputText("tgt_emoji", m_auto_emoji_edit, sizeof(m_auto_emoji_edit), "Paste emoji or name:id", ImGui::GetContentRegionAvail().x - 66);
				ImGui::SameLine(0, 4);
				if (Ui::Button("Add", 58, Ui::ButtonSubtle, 26) && !Trimmed(m_auto_emoji_edit).empty())
				{
					if (automatic->AddEmoji(current->m_id, m_auto_emoji_edit)) { memset(m_auto_emoji_edit, 0, sizeof(m_auto_emoji_edit)); m_store.Save(); }
				}
				ImGui::Dummy(ImVec2(0, 4));
				if (current->m_emojis.empty()) Ui::Tiny("No reactions yet.");
				for (size_t i = 0; i < current->m_emojis.size(); i++)
				{
					ImGui::PushID((int)i + 2700);
					if (Ui::Button((current->m_emojis[i].Display() + "  x").c_str(), 0, Ui::ButtonQuiet, 22)) { automatic->RemoveEmoji(current->m_id, i); m_store.Save(); ImGui::PopID(); break; }
					if (i % 3 != 2) ImGui::SameLine(0, 4);
					ImGui::PopID();
				}
				ImGui::Dummy(ImVec2(0, 8));
				if (g_font_small) ImGui::TextDisabled("DELETE AFTER");
				const char* modes[3] = { "Keep", "My reply", "On keyword" };
				int mode = current->m_delete_after > 0 ? (current->m_delete_scope == 1 ? 2 : 1) : 0;
				int before_mode = mode;
				Ui::Combo("tgt_del_mode", &mode, modes, 3, 0);
				if (mode != before_mode)
				{
					int seconds = mode == 0 ? 0 : (current->m_delete_after > 0 ? current->m_delete_after : 60);
					automatic->SetDeleteAfter(current->m_id, seconds);
					automatic->SetDeleteScope(current->m_id, mode == 2 ? 1 : 0);
					m_store.Save();
				}
				if (mode != 0)
				{
					const char* labels[7] = { "5 sec", "15 sec", "30 sec", "1 min", "5 min", "15 min", "1 hour" };
					int values[7] = { 5, 15, 30, 60, 300, 900, 3600 };
					int pick = 2;
					for (int i = 0; i < 7; i++) if (values[i] == current->m_delete_after) pick = i;
					int before_pick = pick;
					Ui::Combo("tgt_del_time", &pick, labels, 7, 0);
					if (pick != before_pick) { automatic->SetDeleteAfter(current->m_id, values[pick]); m_store.Save(); }
				}
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
		}
		else
		{
			Ui::BeginCard("##no_targets");
			Ui::CardHeader("Reply targets", "People whose new messages are answered");
			Ui::InputText("behavior_target_id", m_auto_id_edit, sizeof(m_auto_id_edit), "User id, like 123456789", ImGui::GetContentRegionAvail().x - 200);
			ImGui::SameLine(0, 6);
			if (Ui::Button("Add target", 80, Ui::ButtonSubtle, 26) && !Trimmed(m_auto_id_edit).empty())
			{
				std::string error;
				if (automatic->AddTarget(Trimmed(m_auto_id_edit), error)) { m_auto_tab = Trimmed(m_auto_id_edit); memset(m_auto_id_edit, 0, sizeof(m_auto_id_edit)); m_store.Save(); }
				else m_auto_error = error;
			}
			ImGui::SameLine(0, 6);
			if (Ui::Button("All members", 104, Ui::ButtonSubtle, 26))
			{
				std::string error;
				if (automatic->AddTarget("*", error)) { m_auto_tab = "*"; m_store.Save(); }
				else m_auto_error = error;
			}
			if (!m_auto_error.empty()) Ui::Tiny(m_auto_error.c_str());
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
		}
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##behavior_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##persona");
			Ui::CardHeader("Persona", "Leave empty for the built-in casual persona");
			if (MultilineBox("persona_prompt", m_rsp_prompt, sizeof(m_rsp_prompt), 112))
			{
				rsp->SetPrompt(m_rsp_prompt);
				m_rsp_prompt_from_xiv = false;
				m_store_dirty = true;
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##triggers");
			Ui::CardHeader("Triggers", "When the responder is allowed to answer");
			{
				bool value = rsp->ReplyMine();
				if (Ui::ToggleRow("trig_reply", "Reply to my messages", "Answers replies to messages you sent", &value)) { rsp->SetReplyMine(value); m_rsp_reply_mine = value; m_store_dirty = true; }
				value = rsp->MentionMe();
				if (Ui::ToggleRow("trig_mention", "Mention me", "Answers direct mentions", &value)) { rsp->SetMentionMe(value); m_rsp_mention_me = value; m_store_dirty = true; }
				value = rsp->TypingOn();
				if (Ui::ToggleRow("trig_typing", "Typing dots", "Shows the typing indicator while thinking", &value)) { rsp->SetTypingOn(value); m_rsp_typing = value; m_store_dirty = true; }
				value = rsp->Loose();
				if (Ui::ToggleRow("trig_loose", "Context scan", "Also answer plain messages aimed at you", &value)) { rsp->SetLoose(value); m_store_dirty = true; }
				value = rsp->DmOn();
				if (Ui::ToggleRow("trig_dm", "DM mode", "Private messages from the people picked in Watch DMs count as addressed", &value)) { rsp->SetDmOn(value); m_rsp_dm_on = value; m_store_dirty = true; }
				value = rsp->VisionOn();
				if (Ui::ToggleRow("trig_vision", "Vision", "Read attached images", &value)) { rsp->SetVisionOn(value); m_rsp_vision_on = value; m_store_dirty = true; }
				value = rsp->VoiceOn();
				if (Ui::ToggleRow("trig_voice", "Voice recognition", "Transcribe voice messages and answer them in text", &value)) { rsp->SetVoiceOn(value); m_rsp_voice_on = value; m_store_dirty = true; }
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##style");
			Ui::CardHeader("Style", "Applied after the model returns a draft");
			Ui::PushTableStyle();
			if (ImGui::BeginTable("##style_grid", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				const char* tones[3] = { "Normal tone", "Aggressive", "Xivivide" };
				int tone = rsp->Tone();
				Ui::FieldLabel("TONE");
				if (Ui::Combo("style_tone", &tone, tones, 3, 0))
				{
					rsp->SetTone(tone);
					if (tone != 2 && (m_rsp_prompt_from_xiv || std::string(m_rsp_prompt) == kXivividePrompt))
					{
						m_rsp_prompt[0] = 0;
						m_rsp_prompt_from_xiv = false;
						rsp->SetPrompt("");
					}
					m_store_dirty = true;
				}
				ImGui::TableNextColumn();
				const char* fx[TextFx::FxCount] = { "No text fx", "Ghost", "Bold", "Italic", "Mono", "Small caps", "Strikethrough", "Underline", "Zalgo", "Bold italic", "Wide", "Bubble", "Flipped", "Spoiler" };
				int fx_index = rsp->Fx();
				Ui::FieldLabel("TEXT FX");
				if (Ui::Combo("style_fx", &fx_index, fx, TextFx::Count(), 0)) { rsp->SetFx(fx_index); m_rsp_fx = fx_index; m_store_dirty = true; }
				ImGui::EndTable();
			}
			Ui::PopTableStyle();
			if (rsp->Tone() == 2)
			{
				ImGui::Dummy(ImVec2(0, 6));
				Ui::FieldLabel("XIVIVIDE TEMPLATE");
				Ui::HelpText("Phrase bank: че папе / чо маме / чо бабке гренни / че деду / как тя факали / все ты / рассуждение в хуй / фантазируй на член / в зеркальный хуй. The prompt uses these patterns and throws every question back.");
				if (Ui::Button("Load Xivivide persona", 168, Ui::ButtonSubtle, 26))
				{
					strncpy_s(m_rsp_prompt, kXivividePrompt, sizeof(m_rsp_prompt) - 1);
					m_rsp_prompt_from_xiv = true;
					rsp->SetPrompt(m_rsp_prompt);
					m_store_dirty = true;
				}
			}
			ImGui::Dummy(ImVec2(0, 4));
			{
				bool value = rsp->English();
				if (Ui::ToggleRow("style_en", "English", "Always answer in English", &value)) { rsp->SetEnglish(value); m_store_dirty = true; }
				value = rsp->AiText();
				if (Ui::ToggleRow("style_ai", "AI style text", "Allow longer, structured answers", &value)) { rsp->SetAiText(value); m_store_dirty = true; }
				value = rsp->Emojis();
				if (Ui::ToggleRow("style_emoji", "Emojis", "Occasionally use emoji", &value)) { rsp->SetEmojis(value); m_store_dirty = true; }
				value = rsp->Lowercase();
				if (Ui::ToggleRow("style_lower", "Lowercase", "Drop capital letters", &value)) { rsp->SetLowercase(value); m_store_dirty = true; }
				value = rsp->Varied();
				if (Ui::ToggleRow("style_varied", "No repeat", "Avoid sending the same answer twice", &value)) { rsp->SetVaried(value); m_store_dirty = true; }
				value = rsp->Mirror();
				if (Ui::ToggleRow("style_mirror", "Mirror style", "Match the tone of the other person", &value)) { rsp->SetMirror(value); m_store_dirty = true; }
				value = rsp->SummaryOn();
				if (Ui::ToggleRow("style_summary", "Summarize", "Keep a rolling summary of the conversation", &value)) { rsp->SetSummaryOn(value); m_store_dirty = true; }
			}
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##context");
			Ui::CardHeader("Context", "");
			Ui::FieldLabel("MESSAGES IN CONTEXT");
			ImGui::SetNextItemWidth(96);
			ImGui::InputInt("##rsp_ctx", &m_rsp_context, 0, 0);
			if (m_rsp_context < 4) m_rsp_context = 4;
			if (m_rsp_context > 40) m_rsp_context = 40;
			if (ImGui::IsItemDeactivatedAfterEdit()) { rsp->SetContext(m_rsp_context); m_store_dirty = true; }
			ImGui::Dummy(ImVec2(0, 4));
			{
				bool value = rsp->ReadDelay();
				if (Ui::ToggleRow("ctx_read", "Read delay", "Pause before answering like a person", &value)) { rsp->SetReadDelay(value); m_store_dirty = true; }
				value = rsp->FillSkip();
				if (Ui::ToggleRow("ctx_fill", "Skip fillers", "No answer to bare ok or lol", &value)) { rsp->SetFillSkip(value); m_store_dirty = true; }
			}
			Ui::FieldLabel("MINIMUM LENGTH");
			ImGui::SetNextItemWidth(96);
			ImGui::InputInt("##rsp_minlen", &m_rsp_min_len, 0, 0);
			if (m_rsp_min_len < 0) m_rsp_min_len = 0;
			if (m_rsp_min_len > 50) m_rsp_min_len = 50;
			if (ImGui::IsItemDeactivatedAfterEdit()) { rsp->SetMinLen(m_rsp_min_len); m_store_dirty = true; }
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##kw_filter");
			Ui::CardHeader("Keyword filter", "");
			Ui::InputText("rsp_kw_add", m_rsp_keyword, sizeof(m_rsp_keyword), "Keyword, Enter to add", ImGui::GetContentRegionAvail().x - 58);
			ImGui::SameLine(0, 4);
			if (Ui::Button("Add", 52, Ui::ButtonSubtle, 26) && !Trimmed(m_rsp_keyword).empty())
			{
				auto keywords = rsp->Keywords();
				keywords.push_back(Trimmed(m_rsp_keyword));
				rsp->SetKeywords(keywords);
				memset(m_rsp_keyword, 0, sizeof(m_rsp_keyword));
				m_store_dirty = true;
			}
			ImGui::Dummy(ImVec2(0, 4));
			{
				auto keywords = rsp->Keywords();
				if (keywords.empty()) Ui::Tiny("No filter. Every message gets considered.");
				for (size_t i = 0; i < keywords.size(); i++)
				{
					ImGui::PushID((int)i + 2800);
					if (Ui::Button((keywords[i] + "  x").c_str(), 0, Ui::ButtonQuiet, 22))
					{
						auto next = rsp->Keywords();
						next.erase(next.begin() + i);
						rsp->SetKeywords(next);
						m_store_dirty = true;
						ImGui::PopID();
						break;
					}
					ImGui::PopID();
				}
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##user_filter");
			Ui::CardHeader("User filter", "");
			{
				const char* modes[3] = { "All", "Blacklist", "Whitelist" };
				int mode = rsp->FilterMode();
				int before = mode;
				Ui::TabBar("filter_mode", modes, 3, &mode);
				if (before != mode) { rsp->SetFilterMode(mode); m_rsp_filter_mode = mode; m_store_dirty = true; }
			}
			ImGui::Dummy(ImVec2(0, 4));
			Ui::InputText("filter_ids", m_rsp_filter_ids, sizeof(m_rsp_filter_ids), "User ids, comma separated", 0);
			{
				std::string ids = m_rsp_filter_ids;
				for (char& c : ids) if (c == 59 || c == 10 || c == 9) c = 44;
				std::vector<std::string> parsed;
				std::string part;
				for (char c : ids) { if (c == 44) { std::string item = Trimmed(part); if (!item.empty()) parsed.push_back(item); part.clear(); } else part += c; }
				std::string item = Trimmed(part);
				if (!item.empty()) parsed.push_back(item);
				if (ImGui::IsItemDeactivatedAfterEdit()) rsp->SetFilterIds(parsed);
			}
			Ui::Tiny("Blacklist never answers these users. Whitelist answers only them.");
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##memory");
			Ui::CardHeader("Memory", "");
			{
				bool value = rsp->MemOn();
				if (Ui::ToggleRow("mem_on", "Remember facts", "Cards grow as you talk and ride into every prompt", &value)) { rsp->SetMemOn(value); m_store_dirty = true; }
			}
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiAutoDelivery()
	{
		C_Responder* rsp = m_store.Responder();
		C_Auto* automatic = m_store.Auto();
		auto channels = FlatChannels();
		automatic->SetSnapshot(channels);
		rsp->SetSnapshot(channels);
		rsp->SetMyId(m_store.MeId());
		rsp->SetIdentity(m_store.MeName());
		if (channels.empty())
		{
			Ui::Banner("Servers and channels not loaded", "Both responders need a loaded channel list before they can watch anything. Open Sender, load servers, then pick channels and select them here.", true);
			if (Ui::Button("Open Sender - Channels", 168, Ui::ButtonSubtle, 26))
			{
				m_tab = 3;
				m_ui_sender_tab = 3;
				m_ui_reset_scroll = true;
			}
			ImGui::Dummy(ImVec2(0, 10));
		}
		{
			std::vector<S_ResponderAccount> push;
			auto picked = m_store.ResponderAccounts();
			auto accounts = m_store.Accounts();
			for (size_t i = 0; i < picked.size(); i++)
			{
				for (size_t k = 0; k < accounts.size(); k++)
				{
					if (accounts[k].m_id == picked[i])
					{
						S_ResponderAccount item;
						item.m_id = accounts[k].m_id;
						item.m_name = accounts[k].m_name;
						item.m_client.SetToken(accounts[k].m_token);
						push.push_back(item);
						break;
					}
				}
			}
			rsp->SetAccounts(push);
		}
		{
			std::vector<S_AutoAccount> push;
			auto picked = m_store.AutoAccounts();
			auto accounts = m_store.Accounts();
			for (size_t i = 0; i < picked.size(); i++)
			{
				for (size_t k = 0; k < accounts.size(); k++)
				{
					if (accounts[k].m_id == picked[i])
					{
						S_AutoAccount item;
						item.m_id = accounts[k].m_id;
						item.m_name = accounts[k].m_name;
						item.m_token = accounts[k].m_token;
						push.push_back(item);
						break;
					}
				}
			}
			automatic->SetAccounts(push);
		}
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##runtime_row", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("rsp", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("auto", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##rsp_runtime");
			Ui::CardHeader("LLM responder", "Context aware replies");
			{
				bool running = rsp->Running();
				bool ready = rsp->WatchCount() > 0 || rsp->DmWatchCount() > 0;
				Ui::Pill(running ? "Running" : "Stopped", running ? Ui::PillGreen : Ui::PillNeutral);
				ImGui::SameLine(0, 8);
				if (g_font_small) ImGui::TextDisabled("%s channels, %s DMs", FormatU64(rsp->WatchCount()).c_str(), FormatU64(rsp->DmWatchCount()).c_str());
				ImGui::Dummy(ImVec2(0, 8));
				if (Ui::Button(running ? "Stop" : "Start", 88, running ? Ui::ButtonSubtle : Ui::ButtonPrimary, 28, !running && !ready))
				{
					if (running) rsp->Stop();
					else if (m_store.Logged()) rsp->Start();
				}
				ImGui::SameLine(0, 6);
				if (Ui::Button(m_rsp_busy ? "Checking..." : "Check now", 100, Ui::ButtonSubtle, 28, m_rsp_busy || !ready))
				{
					m_rsp_busy = true;
					C_Responder* target = rsp;
					SpawnBackground([this, target]() { target->PollOnce(); m_rsp_busy = false; });
				}
				if (!ready && g_font_small) { ImGui::Dummy(ImVec2(0, 4)); ImGui::TextDisabled("Pick channels or people in Watch DMs below."); }
				ImGui::Dummy(ImVec2(0, 6));
				Ui::KeyValue("Every", (FormatI32(rsp->Interval()) + " sec").c_str(), true);
				{
					auto providers = rsp->Llm().Providers();
					int active = rsp->Llm().ActiveProvider();
					std::string name = (active >= 0 && (size_t)active < providers.size()) ? providers[(size_t)active].m_name : "none";
					Ui::KeyValue("Provider", Short(name, 22).c_str(), true);
				}
			}
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##auto_runtime");
			Ui::CardHeader("Auto replies", "Saved answers and reactions");
			{
				bool running = automatic->Running();
				bool ready = automatic->WatchCount() > 0 && automatic->Count() > 0;
				Ui::Pill(running ? "Running" : "Stopped", running ? Ui::PillGreen : Ui::PillNeutral);
				ImGui::SameLine(0, 8);
				if (g_font_small) ImGui::TextDisabled("%s targets", FormatU64(automatic->Count()).c_str());
				ImGui::Dummy(ImVec2(0, 8));
				if (Ui::Button(running ? "Stop" : "Start", 88, running ? Ui::ButtonSubtle : Ui::ButtonPrimary, 28, !running && !ready))
				{
					if (running) automatic->Stop();
					else if (m_store.Logged()) automatic->Start();
				}
				ImGui::SameLine(0, 6);
				if (Ui::Button(m_auto_busy ? "Checking..." : "Check now", 100, Ui::ButtonSubtle, 28, m_auto_busy || !ready))
				{
					m_auto_busy = true;
					C_Auto* target = automatic;
					SpawnBackground([this, target]() { target->PollOnce(); m_auto_busy = false; });
				}
				if (!ready && g_font_small) { ImGui::Dummy(ImVec2(0, 4)); ImGui::TextDisabled("Pick a channel below and add an auto reply."); }
				ImGui::Dummy(ImVec2(0, 6));
				Ui::KeyValue("Every", (FormatI32(automatic->Interval()) + " sec").c_str(), true);
				Ui::KeyValue("Channels", (FormatU64(automatic->WatchCount()) + " watched").c_str(), true);
			}
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
		ImGui::Dummy(ImVec2(0, 12));
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##delivery_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##timing");
			Ui::CardHeader("Timing", "How fast the responder acts");
			Ui::PushTableStyle();
			if (ImGui::BeginTable("##timing_grid", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::FieldLabel("POLL INTERVAL");
				ImGui::SetNextItemWidth(110);
				ImGui::InputInt("##rsp_int", &m_rsp_interval, 0, 0);
				if (m_rsp_interval < 2) m_rsp_interval = 2;
				if (m_rsp_interval > 120) m_rsp_interval = 120;
				if (ImGui::IsItemDeactivatedAfterEdit()) { rsp->SetInterval(m_rsp_interval); m_store_dirty = true; }
				ImGui::TableNextColumn();
				Ui::FieldLabel("COOLDOWN");
				ImGui::SetNextItemWidth(110);
				ImGui::InputInt("##rsp_cool", &m_rsp_cooldown, 0, 0);
				if (m_rsp_cooldown < 0) m_rsp_cooldown = 0;
				if (m_rsp_cooldown > 600) m_rsp_cooldown = 600;
				if (ImGui::IsItemDeactivatedAfterEdit()) { rsp->SetCooldown(m_rsp_cooldown); m_store_dirty = true; }
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::FieldLabel("MAX DELAY");
				ImGui::SetNextItemWidth(110);
				ImGui::InputInt("##rsp_delay", &m_rsp_delay, 0, 0);
				if (m_rsp_delay < 0) m_rsp_delay = 0;
				if (m_rsp_delay > 120) m_rsp_delay = 120;
				if (ImGui::IsItemDeactivatedAfterEdit()) { rsp->SetDelay(m_rsp_delay); m_store_dirty = true; }
				ImGui::TableNextColumn();
				Ui::FieldLabel("AUTO REPLY INTERVAL");
				ImGui::SetNextItemWidth(110);
				ImGui::InputInt("##auto_int", &m_auto_interval, 0, 0);
				if (m_auto_interval < 2) m_auto_interval = 2;
				if (m_auto_interval > 120) m_auto_interval = 120;
				if (ImGui::IsItemDeactivatedAfterEdit()) { automatic->SetInterval(m_auto_interval); m_store_dirty = true; }
				ImGui::EndTable();
			}
			Ui::PopTableStyle();
			{
				bool value = rsp->ReadDelay();
				if (Ui::ToggleRow("del_read", "Read delay", "Pause before answering like a person", &value)) { rsp->SetReadDelay(value); m_store_dirty = true; }
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##reply_accounts");
			Ui::CardHeader("Reply as", "Accounts the LLM responder can post from");
			{
				auto picked = m_store.ResponderAccounts();
				auto accounts = m_store.Accounts();
				if (accounts.empty()) Ui::Tiny("No accounts yet. Add one in Settings.");
				int shown = 0;
				for (size_t i = 0; i < accounts.size(); i++)
				{
					bool on = false;
					for (size_t k = 0; k < picked.size(); k++) if (picked[k] == accounts[i].m_id) { on = true; break; }
					ImGui::PushID((int)i + 2900);
					std::string label = accounts[i].m_name;
					if (Ui::Check(label.c_str(), &on))
					{
						std::vector<std::string> next = picked;
						if (on) next.push_back(accounts[i].m_id);
						else for (size_t k = 0; k < next.size(); k++) if (next[k] == accounts[i].m_id) { next.erase(next.begin() + k); break; }
						m_store.SetResponderAccounts(next);
						m_store_dirty = true;
					}
					ImGui::PopID();
					if (shown % 2 == 0) ImGui::SameLine(0, 20);
					shown++;
				}
				if (!accounts.empty() && picked.empty()) Ui::Tiny("Replies go from the main account until you pick one.");
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##watch_channels", 330);
			Ui::CardHeader("Watch channels", "Channels the LLM responder reads");
			{
				auto channels = FlatChannels();
				if (channels.empty()) Ui::Tiny("Load channels in Sender first.");
				if (!channels.empty())
				{
					if (Ui::Button("First 30", 74, Ui::ButtonQuiet, 22))
					{
						for (size_t i = 0; i < channels.size() && i < 30; i++) rsp->SetWatch(channels[i].m_id, true);
						m_store_dirty = true;
					}
					ImGui::SameLine(0, 4);
					if (Ui::Button("Clear all", 74, Ui::ButtonQuiet, 22)) { for (auto& channel : channels) rsp->SetWatch(channel.m_id, false); m_store_dirty = true; }
				}
				ImGui::BeginChild("##rsp_watch_list", ImVec2(0, 200), ImGuiChildFlags_None, ImGuiWindowFlags_AlwaysVerticalScrollbar);
				if (ImGui::BeginTable("##rsp_watch_cols", 3, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoBordersInBody))
				{
					int col = 0;
					for (auto& channel : channels)
					{
						if (col == 0) ImGui::TableNextRow();
						ImGui::TableNextColumn();
						bool on = rsp->IsWatched(channel.m_id);
						ImGui::PushID(channel.m_id.c_str());
						std::string label = "#" + Short(channel.m_name, 16);
						if (Ui::Check(label.c_str(), &on)) { rsp->SetWatch(channel.m_id, on); m_store_dirty = true; }
						ImGui::PopID();
						col = (col + 1) % 3;
					}
					ImGui::EndTable();
				}
				ImGui::EndChild();
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##watch_dms", 258);
			Ui::CardHeader("Watch DMs", "People in private messages the responder answers");
			{
				auto dms = rsp->DmList();
				if (Ui::Button("Refresh", 74, Ui::ButtonQuiet, 22) && !m_rsp_dm_busy)
				{
					m_rsp_dm_busy = true;
					C_Responder* target = rsp;
					SpawnBackground([this, target]() { target->RefreshDms(); m_rsp_dm_busy = false; });
				}
				if (m_rsp_dm_busy)
				{
					ImGui::SameLine(0, 6);
					Ui::Tiny("loading...");
				}
				if (!dms.empty())
				{
					ImGui::SameLine(0, 6);
					if (Ui::Button("Select all", 74, Ui::ButtonQuiet, 22))
					{
						for (auto& dm : dms) rsp->SetDmWatch(dm.m_id, true);
						m_store_dirty = true;
					}
					ImGui::SameLine(0, 4);
					if (Ui::Button("Clear", 54, Ui::ButtonQuiet, 22))
					{
						for (auto& dm : dms) rsp->SetDmWatch(dm.m_id, false);
						m_store_dirty = true;
					}
				}
				if (dms.empty() && !m_rsp_dm_busy)
					Ui::Tiny("Press Refresh to load the people you have DMs with.");
				ImGui::BeginChild("##rsp_dm_list", ImVec2(0, 150), ImGuiChildFlags_None, ImGuiWindowFlags_AlwaysVerticalScrollbar);
				for (auto& dm : dms)
				{
					bool on = rsp->IsDmWatched(dm.m_id);
					ImGui::PushID(dm.m_id.c_str());
					std::string label = (dm.m_kind == 3 ? "[group] " : "") + Short(dm.m_name, 26);
					if (Ui::Check(label.c_str(), &on)) { rsp->SetDmWatch(dm.m_id, on); m_store_dirty = true; }
					ImGui::PopID();
				}
				ImGui::EndChild();
				if (!dms.empty())
				{
					if (rsp->DmWatchCount() == 0)
						Ui::Tiny("No people selected: private messages are ignored.");
					else
						Ui::Tiny((FormatU64(rsp->DmWatchCount()) + " of " + FormatU64(dms.size()) + " people selected").c_str());
				}
			}
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##special_modes");
			Ui::CardHeader("Special modes", "");
			{
				bool judge = rsp->JudgeOn();
				if (Ui::ToggleRow("del_judge", "Judge review", "Second model checks before sending", &judge)) { rsp->SetJudgeOn(judge); m_store_dirty = true; }
				if (rsp->JudgeOn())
				{
					auto models = rsp->Llm().Models();
					std::vector<std::string> labels;
					std::vector<const char*> items;
					labels.push_back("Rotation model##judge");
					for (size_t i = 0; i < models.size(); i++) if (models[i].m_on) labels.push_back(models[i].m_name + "##judge" + FormatU64(i));
					for (auto& label : labels) items.push_back(label.c_str());
					int pick = 0;
					std::string current = rsp->JudgeModel();
					for (size_t i = 1; i < labels.size(); i++) if (labels[i].rfind(current, 0) == 0 && !current.empty()) pick = (int)i;
					int before = pick;
					Ui::Combo("judge_model", &pick, items.data(), (int)items.size(), 0);
					if (pick != before) { rsp->SetJudgeModel(pick == 0 ? "" : models[(size_t)pick - 1].m_name); m_store_dirty = true; }
				}
				bool voice = rsp->VoiceReply();
				if (Ui::ToggleRow("del_voice", "Voice reply", "Send a voice message when asked", &voice)) { rsp->SetVoiceReply(voice); m_store_dirty = true; }
				bool refreply = rsp->RefReply();
				if (Ui::ToggleRow("del_refreply", "Reply to message", "On: answer as a reply to their message. Off: send a plain message", &refreply)) { rsp->SetRefReply(refreply); m_rsp_ref_reply = refreply; m_store_dirty = true; }
				bool batching = rsp->BatchOn();
				if (Ui::ToggleRow("del_batching", "Batch messages", "Collect several messages sent in a row and answer them all at once", &batching)) { rsp->SetBatchOn(batching); m_rsp_batch_on = batching; m_store_dirty = true; }
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##auto_accounts");
			Ui::CardHeader("Auto reply accounts", "Reply accounts");
			{
				auto picked = m_store.AutoAccounts();
				auto accounts = m_store.Accounts();
				if (accounts.empty()) Ui::Tiny("No accounts yet.");
				for (size_t i = 0; i < accounts.size(); i++)
				{
					bool on = false;
					for (size_t k = 0; k < picked.size(); k++) if (picked[k] == accounts[i].m_id) { on = true; break; }
					ImGui::PushID((int)i + 3100);
					std::string label = accounts[i].m_name;
					if (Ui::Check(label.c_str(), &on))
					{
						std::vector<std::string> next = picked;
						if (on) next.push_back(accounts[i].m_id);
						else for (size_t k = 0; k < next.size(); k++) if (next[k] == accounts[i].m_id) { next.erase(next.begin() + k); break; }
						m_store.SetAutoAccounts(next);
						m_store_dirty = true;
					}
					ImGui::PopID();
				}
				ImGui::BeginChild("##auto_token_box", ImVec2(0, 66), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
				Ui::InputText("auto_token", m_auto_token, sizeof(m_auto_token), "Paste token to add account", ImGui::GetContentRegionAvail().x - 78);
				ImGui::SameLine(0, 4);
				if (Ui::Button("Add", 72, Ui::ButtonSubtle, 26) && !Trimmed(m_auto_token).empty())
				{
					std::string token = Trimmed(m_auto_token);
					C_DiscordClient check;
					check.SetToken(token);
					std::string name;
					std::string id;
					if (!check.CheckToken(name, id)) m_auto_token_error = "Bad token";
					else
					{
						m_store.AddOrUpdateAccount(id, name, token);
						std::vector<std::string> next = m_store.AutoAccounts();
						bool known = false;
						for (size_t k = 0; k < next.size(); k++) if (next[k] == id) { known = true; break; }
						if (!known) next.push_back(id);
						m_store.SetAutoAccounts(next);
						m_auto_token_error.clear();
						memset(m_auto_token, 0, sizeof(m_auto_token));
						m_store.Save();
					}
				}
				if (!m_auto_token_error.empty()) Ui::Tiny(m_auto_token_error.c_str());
				ImGui::EndChild();
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##auto_watch", 300);
			Ui::CardHeader("Auto reply channels", "Post channels");
			{
				auto channels = FlatChannels();
				if (channels.empty()) Ui::Tiny("Load channels in Sender first.");
				ImGui::BeginChild("##auto_watch_list", ImVec2(0, 178), ImGuiChildFlags_None, ImGuiWindowFlags_AlwaysVerticalScrollbar);
				if (ImGui::BeginTable("##auto_watch_cols", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoBordersInBody))
				{
					int col = 0;
					for (auto& channel : channels)
					{
						if (col == 0) ImGui::TableNextRow();
						ImGui::TableNextColumn();
						bool on = automatic->IsWatched(channel.m_id);
						ImGui::PushID(channel.m_id.c_str());
						std::string label = "#" + Short(channel.m_name, 16);
						if (Ui::Check(label.c_str(), &on)) { automatic->SetWatch(channel.m_id, on); m_store_dirty = true; }
						ImGui::PopID();
						col = (col + 1) % 2;
					}
					ImGui::EndTable();
				}
				ImGui::EndChild();
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##delivery_notes");
			Ui::CardHeader("Before you start", "");
			Ui::HelpText("Both workers run on a timer. Start them only while you are at the keyboard.");
			Ui::HelpText("Messages are posted from the selected accounts. Empty selection falls back to the main account.");
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiAutoActivity()
	{
		C_Responder* rsp = m_store.Responder();
		C_Auto* automatic = m_store.Auto();
		auto logs = rsp->Logs();
		auto targets = automatic->All();
		u64 replies = 0;
		u64 skips = 0;
		u64 errors = 0;
		u64 auto_events = 0;
		for (auto& log : logs)
		{
			if (log.m_kind == "reply") replies++;
			else if (log.m_kind == "error") errors++;
			else skips++;
		}
		for (auto* target : targets) auto_events += target->m_logs.size();
		float full = ImGui::GetContentRegionAvail().x;
		float gap = 10.0f;
		float stat_w = (full - gap * 3.0f) / 4.0f;
		ImVec2 sp = ImGui::GetCursorScreenPos();
		ImDrawList* sd = ImGui::GetWindowDrawList();
		const char* labels[4] = { "REPLIES", "SKIPPED", "ERRORS", "AUTO EVENTS" };
		std::string values[4] = { FormatU64(replies), FormatU64(skips), FormatU64(errors), FormatU64(auto_events) };
		std::string subs[4] = { "In this session", "Trigger did not match", "Provider or network", FormatU64(targets.size()) + " targets watched" };
		ImU32 dots[4] = { Ui::Green, Ui::Text3, errors ? Ui::Red : Ui::Text3, Ui::Accent };
		for (int i = 0; i < 4; i++)
		{
			ImVec2 p = ImVec2(sp.x + (stat_w + gap) * i, sp.y);
			sd->AddRectFilled(p, ImVec2(p.x + stat_w, p.y + 72), Ui::Panel, 6.0f);
			sd->AddRect(p, ImVec2(p.x + stat_w, p.y + 72), Ui::Line, 6.0f);
			DrawStat(p, stat_w, labels[i], values[i], subs[i], dots[i]);
		}
		ImGui::Dummy(ImVec2(0, 84));
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##activity_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##log_card", 468);
			Ui::CardHeader("Reply log", "Newest first");
			{
				const char* modes[3] = { "All", "Replies", "Errors" };
				Ui::TabBar("activity_filter", modes, 3, &m_ui_auto_activity);
			}
			ImGui::SameLine(0, 0);
			{
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + w - 56);
				if (Ui::Button("Clear", 56, Ui::ButtonQuiet, 24)) { rsp->ClearLogs(); for (auto* target : targets) target->m_logs.clear(); }
			}
			ImGui::Dummy(ImVec2(0, 4));
			Ui::Divider();
			ImGui::BeginChild("##log_scroll", ImVec2(0, 366), ImGuiChildFlags_None, ImGuiWindowFlags_None);
			int shown = 0;
			for (int i = (int)logs.size() - 1; i >= 0 && shown < 100; i--)
			{
				auto& log = logs[(size_t)i];
				if (m_ui_auto_activity == 1 && log.m_kind != "reply") continue;
				if (m_ui_auto_activity == 2 && log.m_kind != "error") continue;
				ImVec2 p = ImGui::GetCursorScreenPos();
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::PushID((int)i + 3400);
				ImGui::InvisibleButton("##log", ImVec2(w, 40));
				ImDrawList* d = ImGui::GetWindowDrawList();
				d->AddLine(ImVec2(p.x, p.y + 39), ImVec2(p.x + w, p.y + 39), IM_COL32(38, 42, 48, 130), 1.0f);
				ImU32 color = log.m_kind == "reply" ? Ui::Green : (log.m_kind == "error" ? Ui::Red : Ui::Text3);
				d->AddCircleFilled(ImVec2(p.x + 5, p.y + 20), 3.0f, color);
				if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 16, p.y + 7), color, log.m_kind == "reply" ? "REPLY" : (log.m_kind == "error" ? "ERROR" : "SKIP"));
				if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 16, p.y + 22), Ui::Text2, Short(log.m_text, 78).c_str());
				std::string when = Ago(log.m_stamp);
				ImVec2 tw = ImGui::CalcTextSize(when.c_str());
				d->AddText(ImVec2(p.x + w - tw.x - 4, p.y + 13), Ui::Text3, when.c_str());
				ImGui::PopID();
				ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 40));
				shown++;
			}
			if (shown == 0) Ui::Empty("Nothing here yet", "Start the responder and the log will fill up.");
			ImGui::EndChild();
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##auto_feed");
			Ui::CardHeader("Auto replies", "Saved text and reactions");
			{
				bool any = false;
				int shown_auto = 0;
				for (int t = (int)targets.size() - 1; t >= 0 && shown_auto < 8; t--)
				{
					auto* target = targets[(size_t)t];
					for (int i = (int)target->m_logs.size() - 1; i >= 0 && shown_auto < 8; i--)
					{
						auto& log = target->m_logs[(size_t)i];
						any = true;
						ImVec2 p = ImGui::GetCursorScreenPos();
						float w = ImGui::GetContentRegionAvail().x;
						ImGui::Dummy(ImVec2(w, 40));
						ImDrawList* d = ImGui::GetWindowDrawList();
						d->AddLine(ImVec2(p.x, p.y + 39), ImVec2(p.x + w, p.y + 39), IM_COL32(38, 42, 48, 130), 1.0f);
						if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x, p.y + 6), Ui::Text, Short(target->m_name.empty() ? target->m_id : target->m_name, 20).c_str());
						if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x, p.y + 22), Ui::Text3, Short(log.m_text, 40).c_str());
						std::string when = Ago(log.m_stamp);
						ImVec2 tw = ImGui::CalcTextSize(when.c_str());
						d->AddText(ImVec2(p.x + w - tw.x, p.y + 10), Ui::Text3, when.c_str());
						shown_auto++;
					}
				}
				if (!any) Ui::Tiny("Nothing yet. Saved replies appear here after they fire.");
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##activity_rail");
			Ui::CardHeader("Runtime", "");
			{
				bool running = rsp->Running();
				Ui::Pill(running ? "LLM running" : "LLM stopped", running ? Ui::PillGreen : Ui::PillNeutral);
				ImGui::Dummy(ImVec2(0, 3));
				running = automatic->Running();
				Ui::Pill(running ? "Auto running" : "Auto stopped", running ? Ui::PillGreen : Ui::PillNeutral);
			}
			ImGui::Dummy(ImVec2(0, 6));
			Ui::KeyValue("LLM replies", FormatU64(replies).c_str(), true);
			Ui::KeyValue("Auto events", FormatU64(auto_events).c_str(), true);
			Ui::KeyValue("Targets on", (FormatU64(std::count_if(targets.begin(), targets.end(), [](S_AutoTarget* t) { return t->m_on; })) + " / " + FormatU64(targets.size())).c_str(), true);
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##activity_notes");
			Ui::CardHeader("Reading the log", "");
			Ui::HelpText("Reply means a message left the tool. Skip means a trigger matched nothing or the message was filtered.");
			Ui::HelpText("Errors include provider timeouts, rejected tokens and Discord rate limits.");
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiTyping()
	{
		C_Typing* typing = m_store.Typing();
		typing->SetSnapshot(FlatChannels());
		auto channels = FlatChannels();
		auto states = typing->States();
		if (typing->PickedCount() > 0) m_typing_hint.clear();
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##typing_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##typing_channels");
			ImVec2 head = ImGui::GetCursorScreenPos();
			{
				float avail = ImGui::GetContentRegionAvail().x;
				ImGui::SetCursorScreenPos(ImVec2(head.x + avail - 122, head.y - 4));
				if (Ui::Button("Select all", 60, Ui::ButtonQuiet, 22)) { for (auto& channel : channels) typing->SetPick(channel.m_id, true); m_store_dirty = true; }
				ImGui::SameLine(0, 6);
				if (Ui::Button("Clear", 54, Ui::ButtonQuiet, 22)) { typing->ClearPicks(); m_store_dirty = true; }
				ImGui::SetCursorScreenPos(head);
			}
			Ui::CardHeader("Channels", (FormatU64(typing->PickedCount()) + " picked").c_str());
			ImGui::Dummy(ImVec2(0, 4));
			Ui::Divider();
			if (channels.empty())
			{
				Ui::Empty("No channels loaded", "Open Sender and load a server first.");
			}
			else
			{
				ImGui::BeginChild("##typing_list", ImVec2(0, 322), ImGuiChildFlags_None, ImGuiWindowFlags_None);
				for (size_t i = 0; i < channels.size(); i++)
				{
					auto& channel = channels[i];
					bool picked = typing->IsPicked(channel.m_id);
					ImVec2 p = ImGui::GetCursorScreenPos();
					float w = ImGui::GetContentRegionAvail().x;
					ImGui::PushID((int)i + 3700);
					ImGui::InvisibleButton("##row", ImVec2(w, 44));
					if (ImGui::IsItemClicked()) { typing->SetPick(channel.m_id, !picked); picked = !picked; m_store_dirty = true; }
					ImDrawList* d = ImGui::GetWindowDrawList();
					if (ImGui::IsItemHovered()) d->AddRectFilled(p, ImVec2(p.x + w, p.y + 43), Ui::Panel2, 3.0f);
					d->AddLine(ImVec2(p.x, p.y + 43), ImVec2(p.x + w, p.y + 43), IM_COL32(38, 42, 48, 140), 1.0f);
					ImVec2 a = ImVec2(p.x + 2, p.y + 13);
					d->AddRectFilled(a, ImVec2(a.x + 13, a.y + 13), picked ? Ui::Accent : IM_COL32(15, 17, 20, 255), 3.0f);
					d->AddRect(a, ImVec2(a.x + 13, a.y + 13), picked ? Ui::Accent : Ui::LineStrong, 3.0f);
					if (picked) { d->AddLine(ImVec2(a.x + 3, a.y + 6.6f), ImVec2(a.x + 5.4f, a.y + 9.2f), Ui::AccentDark, 1.6f); d->AddLine(ImVec2(a.x + 5.4f, a.y + 9.2f), ImVec2(a.x + 10, a.y + 3.6f), Ui::AccentDark, 1.6f); }
					d->AddText(ImVec2(p.x + 25, p.y + 13), Ui::Text3, "#");
					d->AddText(ImVec2(p.x + 37, p.y + 12), picked ? Ui::Text : Ui::Text2, channel.m_name.c_str());
					std::string info = "Idle";
					ImU32 info_col = Ui::Text3;
					for (auto& state : states)
					{
						if (state.m_id != channel.m_id) continue;
						if (!state.m_error.empty()) { info = Short(state.m_error, 26); info_col = Ui::Red; }
						else if (state.m_last > 0) { info = "Active " + Ago(state.m_last); info_col = Ui::Green; }
						break;
					}
					ImVec2 tw = ImGui::CalcTextSize(info.c_str());
					d->AddText(ImVec2(p.x + w - tw.x - 8, p.y + 13), info_col, info.c_str());
					ImGui::PopID();
				}
				ImGui::EndChild();
			}
			ImGui::Dummy(ImVec2(0, 4));
			Ui::Divider();
			{
				if (g_font_small) ImGui::TextDisabled("%s of %s loaded channels picked", FormatU64(typing->PickedCount()).c_str(), FormatU64(channels.size()).c_str());
				if (!m_typing_hint.empty()) { ImGui::SameLine(0, 10); if (g_font_small) ImGui::TextColored(ImVec4(0.875f, 0.451f, 0.486f, 1.0f), "%s", m_typing_hint.c_str()); }
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + w - 94);
				if (Ui::Button("Load channels", 94, Ui::ButtonQuiet, 24)) { m_tab = 3; m_ui_sender_tab = 3; m_ui_reset_scroll = true; }
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##typing_preview");
			Ui::CardHeader("Preview", "What other members see");
			{
				ImVec2 p = ImGui::GetCursorScreenPos();
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + w, p.y + 72), Ui::Panel2, 4.0f);
				ImGui::GetWindowDrawList()->AddRect(p, ImVec2(p.x + w, p.y + 72), Ui::Line, 4.0f);
				bool live = typing->Running() && typing->PickedCount() > 0;
				std::string who = m_store.MeName().empty() ? "account" : m_store.MeName();
				ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + 20, p.y + 24), 10.0f, Ui::AccentBg);
				ImGui::GetWindowDrawList()->AddCircle(ImVec2(p.x + 20, p.y + 24), 10.0f, IM_COL32(83, 62, 32, 255), 0, 1.0f);
				std::string initial = "A";
				if (!who.empty()) { initial.assign(1, (char)toupper((unsigned char)who[0])); }
				if (g_font_section) ImGui::GetWindowDrawList()->AddText(g_font_section, g_font_section->LegacySize, ImVec2(p.x + 16, p.y + 17), Ui::Accent2, initial.c_str());
				if (g_font_small)
				{
					ImGui::GetWindowDrawList()->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 38, p.y + 18), Ui::Text2, who.c_str());
					std::string tail = live ? " is typing" : " is idle";
					float name_w = ImGui::CalcTextSize(who.c_str()).x;
					ImGui::GetWindowDrawList()->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 38 + name_w, p.y + 18), Ui::Text3, tail.c_str());
				}
				if (live)
				{
					float t = (float)ImGui::GetTime();
					for (int i = 0; i < 3; i++)
					{
						float phase = t * 4.0f - i * 0.55f;
						float glow = 0.35f + 0.65f * (0.5f + 0.5f * sinf(phase));
						ImU32 col = ImGui::GetColorU32(ImVec4(0.878f, 0.627f, 0.294f, glow));
						ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + w - 52 + i * 9, p.y + 24), 2.4f, col);
					}
				}
				if (g_font_small) ImGui::GetWindowDrawList()->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 16, p.y + 48), Ui::Text3, "No message is sent. Discord clears the dots after about 10 seconds.");
				ImGui::Dummy(ImVec2(0, 76));
			}
			Ui::HelpText("The tool refreshes the indicator in every picked channel on the selected interval.");
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##typing_timing");
			Ui::CardHeader("Timing", "");
			Ui::FieldLabel("REFRESH EVERY");
			{
				ImGui::SetNextItemWidth(96);
				ImGui::InputInt("##typing_interval", &m_typing_interval, 0, 0);
				if (m_typing_interval < 3) m_typing_interval = 3;
				if (m_typing_interval > 15) m_typing_interval = 15;
				if (ImGui::IsItemDeactivatedAfterEdit()) { typing->SetInterval(m_typing_interval); m_store_dirty = true; }
			}
			ImGui::Dummy(ImVec2(0, 2));
			Ui::HelpText("Keep below 9 seconds to avoid gaps.");
			Ui::Divider();
			{
				bool running = typing->Running();
				Ui::Pill(running ? "Typing" : "Off", running ? Ui::PillGreen : Ui::PillNeutral);
				ImGui::SameLine(0, 8);
				if (g_font_small) ImGui::TextDisabled("%s channels", FormatU64(typing->PickedCount()).c_str());
				ImGui::Dummy(ImVec2(0, 4));
				Ui::HelpText("Use the Start button in the page header.");
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##typing_account");
			Ui::CardHeader("Account", "");
			{
				std::string who = m_store.MeName().empty() ? "No account" : m_store.MeName();
				Ui::KeyValue("Signed in", who.c_str(), true);
				if (!m_store.Logged()) Ui::Tiny("Sign in under Settings before starting.");
				else Ui::HelpText("Only one account can type in a channel at a time.");
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##typing_rates");
			Ui::CardHeader("Rate limits", "");
			{
				ImVec2 p = ImGui::GetCursorScreenPos();
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + w, p.y + 72), Ui::AccentBg, 4.0f);
				ImGui::GetWindowDrawList()->AddRect(p, ImVec2(p.x + w, p.y + 72), IM_COL32(83, 62, 32, 255), 4.0f);
				ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + 12, p.y + 9), Ui::Accent2, "Typing uses the same per-channel limit.");
				if (g_font_small) ImGui::GetWindowDrawList()->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 12, p.y + 27), Ui::Text2, "Two channels at 5 seconds is safe.");
				if (g_font_small) ImGui::GetWindowDrawList()->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 12, p.y + 43), Ui::Text2, "Dozens of channels will rate limit.");
				ImGui::Dummy(ImVec2(0, 76));
			}
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiWebhooks()
	{
		const char* tabs[7] = { "Send", "Saved", "Message", "Embed", "File", "JSON", "Manage" };
		Ui::TabBar("wh_tabs", tabs, 7, &m_ui_webhooks_tab);
		ImGui::Dummy(ImVec2(0, 12));
		if (m_ui_webhooks_tab == 0) DrawUiWebhooksSend();
		else if (m_ui_webhooks_tab == 1) DrawUiWebhooksSaved();
		else if (m_ui_webhooks_tab == 2) DrawUiWebhooksMessage();
		else if (m_ui_webhooks_tab == 3) DrawUiWebhooksEmbed();
		else if (m_ui_webhooks_tab == 4) DrawUiWebhooksFile();
		else if (m_ui_webhooks_tab == 5) DrawUiWebhooksJson();
		else DrawUiWebhooksManage();
	}
	void C_App::DrawUiWebhooksSaved()
	{
		C_Webhooks* hooks = m_store.Webhooks();
		auto saved = m_store.Hooks();
		if (m_wh_hook_index >= (int)saved.size()) m_wh_hook_index = 0;
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##wh_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##wh_saved");
			ImVec2 head = ImGui::GetCursorScreenPos();
			{
				float avail = ImGui::GetContentRegionAvail().x;
				ImGui::SetCursorScreenPos(ImVec2(head.x + avail - 84, head.y - 4));
				if (Ui::Button("Clear", 84, Ui::ButtonQuiet, 22)) { m_wh_info_ok = false; m_wh_info_error.clear(); m_wh_error.clear(); }
				ImGui::SetCursorScreenPos(head);
			}
			Ui::CardHeader("Saved webhooks", (FormatU64(saved.size()) + " stored in config").c_str());
			if (saved.empty())
			{
				Ui::Empty("No saved webhooks", "Paste a webhook URL below and save it.");
			}
			else
			{
				if (ImGui::BeginTable("##wh_table", 5, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
				{
					ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, 1.2f);
					ImGui::TableSetupColumn("id", ImGuiTableColumnFlags_WidthFixed, 120.0f);
					ImGui::TableSetupColumn("channel", ImGuiTableColumnFlags_WidthFixed, 100.0f);
					ImGui::TableSetupColumn("state", ImGuiTableColumnFlags_WidthFixed, 74.0f);
					ImGui::TableSetupColumn("act", ImGuiTableColumnFlags_WidthFixed, 40.0f);
					ImGui::TableNextRow();
					for (size_t i = 0; i < saved.size(); i++)
					{
						bool active = (int)i == m_wh_hook_index;
						std::string id = saved[i].m_url;
						size_t slash = id.find_last_of('/');
						if (slash != std::string::npos) id = id.substr(slash + 1);
						ImGui::TableNextRow();
						ImGui::TableNextColumn();
						ImGui::PushID((int)i + 3900);
						ImVec2 p = ImGui::GetCursorScreenPos();
						float w = ImGui::GetContentRegionAvail().x;
						float pick = w - 340.0f;
						if (pick < 120.0f) pick = 120.0f;
						ImGui::InvisibleButton("##pick", ImVec2(pick, 42));
						if (ImGui::IsItemClicked())
						{
							m_wh_hook_index = (int)i;
							strncpy_s(m_wh_url, saved[i].m_url.c_str(), sizeof(m_wh_url) - 1);
							m_store.SetLastHook(saved[i].m_url);
							m_store.Save();
						}
						ImDrawList* d = ImGui::GetWindowDrawList();
						if (active) d->AddRectFilled(ImVec2(p.x - 13, p.y - 6), ImVec2(p.x + w + 13, p.y + 36), IM_COL32(28, 31, 36, 150));
						if (ImGui::IsItemHovered()) d->AddRectFilled(p, ImVec2(p.x + pick, p.y + 40), IM_COL32(31, 35, 41, 120), 3.0f);
						d->AddText(ImVec2(p.x, p.y + 3), active ? Ui::Text : Ui::Text2, saved[i].m_name.c_str());
						if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x, p.y + 20), Ui::Text3, active ? "Selected" : "Saved");
						ImGui::TableNextColumn();
						if (g_font_mono) d->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(ImGui::GetCursorScreenPos().x, p.y + 12), Ui::Text3, Short(id, 14).c_str());
						ImGui::TableNextColumn();
						std::string channel = active && m_wh_info_ok ? m_wh_info.m_channel : "-";
						if (!channel.empty() && channel[0] != '#') channel = "#" + channel;
						d->AddText(ImVec2(ImGui::GetCursorScreenPos().x, p.y + 12), Ui::Text3, Short(channel, 12).c_str());
						ImGui::TableNextColumn();
						d->AddCircleFilled(ImVec2(ImGui::GetCursorScreenPos().x + 4, p.y + 17), 3.0f, active && m_wh_info_ok ? Ui::Green : Ui::Text3);
						d->AddText(ImVec2(ImGui::GetCursorScreenPos().x + 12, p.y + 11), Ui::Text3, active ? "In use" : "Saved");
						ImGui::TableNextColumn();
						ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, p.y + 7));
						if (Ui::IconButton("##del", Ui::IconTrash, 24, 12, "Delete this webhook"))
						{
							m_store.RemoveHook(i);
							m_wh_hook_index = 0;
							m_store.Save();
							ImGui::PopID();
							break;
						}
						ImGui::PopID();
					}
					ImGui::EndTable();
				}
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##wh_new");
			Ui::CardHeader("New webhook", "Paste a webhook URL and give it a name");
			Ui::FieldLabel("WEBHOOK URL");
			Ui::InputText("wh_url", m_wh_url, sizeof(m_wh_url), "https://discord.com/api/webhooks/...", -1);
			ImGui::Dummy(ImVec2(0, 6));
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
			if (ImGui::BeginTable("##wh_new_row", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthFixed, 200.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::FieldLabel("SAVE AS");
				Ui::InputText("wh_name", m_wh_hook_name, sizeof(m_wh_hook_name), "Name, like alerts", -1);
				ImGui::TableNextColumn();
				ImGui::Dummy(ImVec2(0, 20));
				if (Ui::Button("Inspect", 92, Ui::ButtonSubtle, 26))
				{
					m_wh_error.clear();
					m_wh_info_ok = false;
					std::string url = Trimmed(m_wh_url);
					if (!C_Webhooks::ValidUrl(url)) m_wh_error = "That is not a Discord webhook URL";
					else
					{
						S_HookInfo info;
						std::string error;
						if (hooks->FetchInfo(url, info, error)) { m_wh_info = info; m_wh_info_ok = true; }
						else m_wh_error = error;
					}
				}
				ImGui::SameLine(0, 6);
				if (Ui::Button("Save webhook", 94, Ui::ButtonPrimary, 26))
				{
					m_wh_error.clear();
					std::string url = Trimmed(m_wh_url);
					std::string name = Trimmed(m_wh_hook_name);
					if (!C_Webhooks::ValidUrl(url)) m_wh_error = "That is not a Discord webhook URL";
					else if (name.empty()) m_wh_error = "Give the webhook a name";
					else if (m_store.AddHook(name, url)) { memset(m_wh_hook_name, 0, sizeof(m_wh_hook_name)); m_wh_hook_index = (int)m_store.Hooks().size() - 1; m_store.Save(); }
					else m_wh_error = "A webhook with that name already exists";
				}
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
			if (!m_wh_error.empty()) Ui::Tiny(m_wh_error.c_str());
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##wh_info");
			Ui::CardHeader("Webhook info", m_wh_info_ok ? "Fetched from Discord" : "Not inspected");
			if (!m_wh_info_ok)
			{
				Ui::HelpText("Paste a URL and hit Inspect to read the name, channel and server without sending anything.");
			}
			else
			{
				Ui::KeyValue("Name", Short(m_wh_info.m_name, 22).c_str(), true);
				Ui::KeyValue("Channel", Short(m_wh_info.m_channel, 22).c_str(), true);
				Ui::KeyValue("Server", Short(m_wh_info.m_guild, 22).c_str(), true);
				Ui::KeyValue("Type", Short(m_wh_info.m_type, 22).c_str(), true);
				Ui::KeyValue("Id", Short(m_wh_info.m_id, 22).c_str(), true);
				Ui::KeyValue("Created", Short(m_wh_info.m_created, 22).c_str(), true);
				Ui::KeyValue("Avatar", Short(m_wh_info.m_avatar, 22).c_str(), true);
				if (!m_wh_info.m_app.empty() && m_wh_info.m_app != "None") Ui::KeyValue("App", Short(m_wh_info.m_app, 22).c_str(), true);
				if (!m_wh_info.m_source.empty() && m_wh_info.m_source != "None") Ui::KeyValue("Source", Short(m_wh_info.m_source, 22).c_str(), true);
				ImGui::Dummy(ImVec2(0, 4));
				if (Ui::Button("Copy info", 88, Ui::ButtonSubtle, 24))
				{
					std::string all = "Name: " + m_wh_info.m_name + "\nType: " + m_wh_info.m_type + "\nId: " + m_wh_info.m_id + "\nCreated: " + m_wh_info.m_created + "\nServer: " + m_wh_info.m_guild + "\nChannel: " + m_wh_info.m_channel + "\nAvatar: " + m_wh_info.m_avatar + "\nApp: " + m_wh_info.m_app + "\nSource: " + m_wh_info.m_source + "\nUrl: " + Trimmed(m_wh_url);
					ImGui::SetClipboardText(all.c_str());
				}
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##wh_stats");
			Ui::CardHeader("Overview", "");
			Ui::KeyValue("Saved", FormatU64(saved.size()).c_str(), true);
			Ui::KeyValue("Selected", saved.empty() ? "none" : Short(saved[(size_t)m_wh_hook_index].m_name, 20).c_str(), true);
			Ui::KeyValue("Progress", (FormatI32(m_wh_done.load()) + " / " + FormatI32(m_wh_count)).c_str(), true);
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##wh_notes");
			Ui::CardHeader("Rate limits", "");
			Ui::HelpText("Discord limits webhook posts per channel. Keep cooldown at 500 ms or higher for bursts.");
			Ui::HelpText("Deleting a saved webhook only removes it from this config. The webhook stays in Discord.");
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiWebhookPicker(const char* id)
	{
		auto saved = m_store.Hooks();
		if (m_wh_hook_index >= (int)saved.size()) m_wh_hook_index = 0;
		if (!saved.empty())
		{
			std::vector<std::string> labels;
			std::vector<const char*> items;
			for (size_t i = 0; i < saved.size(); i++) labels.push_back(saved[i].m_name + "##whpick" + FormatU64(i));
			for (auto& label : labels) items.push_back(label.c_str());
			int before = m_wh_hook_index;
			Ui::Combo(id, &m_wh_hook_index, items.data(), (int)items.size(), 0);
			if (before != m_wh_hook_index && m_wh_hook_index >= 0 && (size_t)m_wh_hook_index < saved.size())
			{
				strncpy_s(m_wh_url, saved[(size_t)m_wh_hook_index].m_url.c_str(), sizeof(m_wh_url) - 1);
				m_store.SetLastHook(m_wh_url);
				m_store.Save();
				m_wh_info_ok = false;
				m_wh_info_error.clear();
			}
		}
		else Ui::Tiny("No saved webhooks. Paste a URL below.");
		if (Ui::InputText("wh_url", m_wh_url, sizeof(m_wh_url), "https://discord.com/api/webhooks/...", -1, true))
		{
			m_wh_info_ok = false;
			m_wh_info_error.clear();
			m_store_dirty = true;
		}
		if (ImGui::IsItemDeactivatedAfterEdit())
		{
			m_store.SetLastHook(Trimmed(m_wh_url));
			m_store.Save();
		}
	}
	void C_App::DrawUiWebhookRail()
	{
		auto saved = m_store.Hooks();
		std::string url = Trimmed(m_wh_url);
		Ui::BeginCard("##wh_rail");
		Ui::CardHeader("Selected webhook", m_wh_info_ok ? "Fetched from Discord" : "Not inspected");
		std::string name = "Custom URL";
		if (url.empty()) name = "none";
		for (size_t i = 0; i < saved.size(); i++) if (saved[i].m_url == url) name = saved[i].m_name;
		Ui::KeyValue("Name", Short(name, 22).c_str(), true);
		if (m_wh_info_ok)
		{
			Ui::KeyValue("Channel", Short(m_wh_info.m_channel, 22).c_str(), true);
			Ui::KeyValue("Type", Short(m_wh_info.m_type, 22).c_str(), true);
			Ui::KeyValue("Id", Short(m_wh_info.m_id, 22).c_str(), true);
			Ui::KeyValue("Avatar", Short(m_wh_info.m_avatar, 22).c_str(), true);
		}
		if (!m_wh_info_error.empty()) Ui::Tiny(m_wh_info_error.c_str());
		if (!url.empty() && g_font_small) ImGui::TextDisabled("%s", Short(url, 44).c_str());
		ImGui::Dummy(ImVec2(0, 6));
		if (Ui::Button("Inspect", 84, Ui::ButtonSubtle, 26, !C_Webhooks::ValidUrl(url)))
		{
			m_wh_info_error.clear();
			m_wh_info_ok = false;
			S_HookInfo info;
			std::string error;
			if (m_store.Webhooks()->FetchInfo(url, info, error)) { m_wh_info = info; m_wh_info_ok = true; }
			else m_wh_info_error = error;
		}
		ImGui::SameLine(0, 6);
		if (Ui::Button("Copy URL", 88, Ui::ButtonQuiet, 26, url.empty())) ImGui::SetClipboardText(url.c_str());
		Ui::EndCard();
		ImGui::Dummy(ImVec2(0, 12));
		Ui::BeginCard("##wh_rail_limits");
		Ui::CardHeader("Rate limits", "");
		Ui::HelpText("Discord limits webhook posts per channel. Keep cooldown at 500 ms or higher for bursts.");
		Ui::HelpText("Fake name and avatar apply only in Fake user mode.");
		Ui::EndCard();
	}
	void C_App::DrawUiWebhooksSend()
	{
		C_Webhooks* hooks = m_store.Webhooks();
		const char* modes[6] = { "Normal", "TTS", "Silent", "Fake user", "Thread", "Embed" };
		const char* helps[6] = {
			"Plain message, sent as the webhook.",
			"Discord reads the message out loud.",
			"No pings and no notifications.",
			"Custom name and avatar on every message.",
			"Send into a thread or forum post by id.",
			"Colored card with a title and text."
		};
		if (m_wh_mode < 0 || m_wh_mode > 5) m_wh_mode = 0;
		if (m_wh_count < 1) m_wh_count = 1;
		if (m_wh_count > 500) m_wh_count = 500;
		if (m_wh_cool < 0) m_wh_cool = 0;
		if (m_wh_cool > 5000) m_wh_cool = 5000;
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##wh_send_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##wh_send");
			Ui::CardHeader("Send as webhook", "Preview exactly what the channel receives");
			Ui::FieldLabel("WEBHOOK");
			DrawUiWebhookPicker("wh_send_pick");
			ImGui::Dummy(ImVec2(0, 8));
			Ui::FieldLabel("MESSAGE");
			MultilineBox("wh_send_text", m_wh_text, sizeof(m_wh_text), 96);
			ImGui::Dummy(ImVec2(0, 6));
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
			if (ImGui::BeginTable("##wh_send_opts", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("mode", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("count", ImGuiTableColumnFlags_WidthFixed, 94.0f);
				ImGui::TableSetupColumn("cool", ImGuiTableColumnFlags_WidthFixed, 108.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::FieldLabel("MODE");
				Ui::Combo("wh_mode", &m_wh_mode, modes, 6, 170);
				ImGui::TableNextColumn();
				Ui::FieldLabel("COUNT");
				ImGui::SetNextItemWidth(70);
				ImGui::InputInt("##wh_count", &m_wh_count, 0, 0);
				if (m_wh_count < 1) m_wh_count = 1;
				if (m_wh_count > 500) m_wh_count = 500;
				ImGui::TableNextColumn();
				Ui::FieldLabel("COOLDOWN");
				ImGui::SetNextItemWidth(80);
				ImGui::InputInt("##wh_cool", &m_wh_cool, 0, 0);
				if (m_wh_cool < 0) m_wh_cool = 0;
				if (m_wh_cool > 5000) m_wh_cool = 5000;
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
			ImGui::Dummy(ImVec2(0, 2));
			Ui::Tiny(helps[m_wh_mode]);
			if (m_wh_mode == 3)
			{
				ImGui::Dummy(ImVec2(0, 2));
				ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
				if (ImGui::BeginTable("##wh_fake", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
				{
					ImGui::TableSetupColumn("user", ImGuiTableColumnFlags_WidthStretch, 1.0f);
					ImGui::TableSetupColumn("avatar", ImGuiTableColumnFlags_WidthStretch, 1.0f);
					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					Ui::FieldLabel("FAKE USERNAME");
					Ui::InputText("wh_user", m_wh_username, sizeof(m_wh_username), "Leave empty for webhook default", -1);
					ImGui::TableNextColumn();
					Ui::FieldLabel("FAKE AVATAR URL");
					Ui::InputText("wh_avatar", m_wh_avatar, sizeof(m_wh_avatar), "Image URL, optional", -1);
					ImGui::EndTable();
				}
				ImGui::PopStyleVar();
			}
			if (m_wh_mode == 4)
			{
				ImGui::Dummy(ImVec2(0, 2));
				Ui::FieldLabel("THREAD ID");
				Ui::InputText("wh_thread", m_wh_thread, sizeof(m_wh_thread), "Thread or forum post id", 240);
			}
			ImGui::Dummy(ImVec2(0, 4));
			if (m_wh_spam_busy)
			{
				Ui::Pill(("Sending " + FormatI32(m_wh_done.load()) + " / " + FormatI32(m_wh_total.load())).c_str(), Ui::PillAmber);
				ImGui::SameLine(0, 8);
				if (Ui::Button("Stop", 60, Ui::ButtonQuiet, 24)) m_wh_cancel.store(true);
				if (m_wh_rl.load() > 0) { ImGui::SameLine(0, 10); Ui::Tiny(("limits " + FormatI32(m_wh_rl.load())).c_str()); }
			}
			else if (Ui::Button("Send message", 116, Ui::ButtonPrimary, 28))
			{
				m_wh_spam_error.clear();
				std::string url = Trimmed(m_wh_url);
				if (!C_Webhooks::ValidUrl(url)) m_wh_spam_error = "Select a saved webhook or paste a URL";
				else if (Trimmed(m_wh_text).empty() && m_wh_count <= 1) m_wh_spam_error = "Write a message";
				else
				{
					m_wh_spam_busy = true;
					m_wh_done = 0;
					m_wh_total = 0;
					m_wh_rl = 0;
					m_wh_cancel.store(false);
					S_HookSpam opts;
					opts.m_mode = m_wh_mode;
					opts.m_text = m_wh_text;
					opts.m_count = m_wh_count;
					opts.m_cooldown_ms = m_wh_cool;
					opts.m_username = m_wh_username;
					opts.m_avatar_url = m_wh_avatar;
					opts.m_thread = m_wh_thread;
					std::thread([this, hooks, url, opts]() { std::string error; hooks->Spam(url, opts, error, &m_wh_done, &m_wh_total, &m_wh_rl, &m_wh_cancel); m_wh_spam_error = error; m_wh_spam_busy = false; }).detach();
				}
			}
			if (!m_wh_spam_error.empty()) Ui::Tiny(m_wh_spam_error.c_str());
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			DrawUiWebhookRail();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiWebhooksMessage()
	{
		C_Webhooks* hooks = m_store.Webhooks();
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##wh_msg_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##wh_msg_card");
			Ui::CardHeader("Message tools", "Inspect, edit or delete a webhook message");
			Ui::FieldLabel("WEBHOOK");
			DrawUiWebhookPicker("wh_msg_pick");
			ImGui::Dummy(ImVec2(0, 8));
			Ui::FieldLabel("MESSAGE ID");
			float id_width = ImGui::GetContentRegionAvail().x - 166.0f;
			Ui::InputText("wh_msg", m_wh_msg, sizeof(m_wh_msg), "Message id", id_width > 120.0f ? id_width : 120.0f, true);
			ImGui::SameLine(0, 6);
			if (Ui::Button("View", 76, Ui::ButtonSubtle, 26))
			{
				m_wh_msg_error.clear();
				std::string url = Trimmed(m_wh_url);
				if (!C_Webhooks::ValidUrl(url)) m_wh_msg_error = "Select a saved webhook or paste a URL";
				else if (Trimmed(m_wh_msg).empty()) m_wh_msg_error = "Paste a message id";
				else
				{
					S_HookMessage message;
					std::string error;
					if (hooks->FetchMessage(url, Trimmed(m_wh_msg), message, error)) { m_wh_view = message; m_wh_view_ok = true; }
					else { m_wh_view_ok = false; m_wh_msg_error = error; }
				}
			}
			ImGui::SameLine(0, 6);
			if (Ui::Button("Delete", 76, Ui::ButtonDanger, 26))
			{
				m_wh_msg_error.clear();
				std::string url = Trimmed(m_wh_url);
				if (!C_Webhooks::ValidUrl(url)) m_wh_msg_error = "Select a saved webhook or paste a URL";
				else if (Trimmed(m_wh_msg).empty()) m_wh_msg_error = "Paste a message id";
				else
				{
					std::string error;
					if (hooks->DeleteHookMessage(url, Trimmed(m_wh_msg), error)) { m_wh_view_ok = false; m_wh_msg_error = "Deleted"; }
					else m_wh_msg_error = error;
				}
			}
			if (m_wh_view_ok)
			{
				ImGui::Dummy(ImVec2(0, 8));
				ImGui::Separator();
				ImGui::Dummy(ImVec2(0, 4));
				Ui::KeyValue("Author", Short(m_wh_view.m_author, 24).c_str(), true);
				Ui::KeyValue("Sent", Short(m_wh_view.m_sent, 24).c_str(), true);
				Ui::KeyValue("Edited", Short(m_wh_view.m_edited, 24).c_str(), true);
				ImGui::Dummy(ImVec2(0, 2));
				Ui::FieldLabel("CONTENT");
				ImGui::PushTextWrapPos(0.0f);
				ImGui::TextWrapped("%s", m_wh_view.m_content.c_str());
				ImGui::PopTextWrapPos();
			}
			ImGui::Dummy(ImVec2(0, 8));
			Ui::FieldLabel("NEW TEXT");
			MultilineBox("wh_edit", m_wh_edit, sizeof(m_wh_edit), 64);
			ImGui::Dummy(ImVec2(0, 6));
			if (Ui::Button("Save edit", 100, Ui::ButtonPrimary, 26))
			{
				m_wh_msg_error.clear();
				std::string url = Trimmed(m_wh_url);
				if (!C_Webhooks::ValidUrl(url)) m_wh_msg_error = "Select a saved webhook or paste a URL";
				else if (Trimmed(m_wh_msg).empty()) m_wh_msg_error = "Paste a message id";
				else if (Trimmed(m_wh_edit).empty()) m_wh_msg_error = "Write the new text";
				else
				{
					std::string error;
					if (hooks->EditHookMessage(url, Trimmed(m_wh_msg), Trimmed(m_wh_edit), error)) m_wh_msg_error = "Saved";
					else m_wh_msg_error = error;
				}
			}
			if (!m_wh_msg_error.empty()) Ui::Tiny(m_wh_msg_error.c_str());
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			DrawUiWebhookRail();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiWebhooksEmbed()
	{
		C_Webhooks* hooks = m_store.Webhooks();
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##wh_emb_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##wh_emb_card");
			Ui::CardHeader("Embed builder", "Colored card with optional fields");
			Ui::FieldLabel("WEBHOOK");
			DrawUiWebhookPicker("wh_emb_pick");
			ImGui::Dummy(ImVec2(0, 8));
			if (ImGui::BeginTable("##wh_emb_top", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("title", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("color", ImGuiTableColumnFlags_WidthFixed, 132.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::FieldLabel("TITLE");
				Ui::InputText("wh_emb_title", m_wh_emb_title, sizeof(m_wh_emb_title), "Optional title", -1);
				ImGui::TableNextColumn();
				Ui::FieldLabel("COLOR");
				Ui::InputText("wh_emb_color", m_wh_emb_color, sizeof(m_wh_emb_color), "RRGGBB", -1, true);
				ImGui::EndTable();
			}
			Ui::FieldLabel("DESCRIPTION");
			MultilineBox("wh_emb_desc", m_wh_emb_desc, sizeof(m_wh_emb_desc), 76);
			ImGui::Dummy(ImVec2(0, 6));
			if (ImGui::BeginTable("##wh_emb_bottom", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("footer", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("thumb", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::FieldLabel("FOOTER");
				Ui::InputText("wh_emb_footer", m_wh_emb_footer, sizeof(m_wh_emb_footer), "Optional footer", -1);
				ImGui::TableNextColumn();
				Ui::FieldLabel("THUMBNAIL URL");
				Ui::InputText("wh_emb_thumb", m_wh_emb_thumb, sizeof(m_wh_emb_thumb), "Optional image URL", -1);
				ImGui::EndTable();
			}
			ImGui::Dummy(ImVec2(0, 6));
			Ui::FieldLabel("FIELDS");
			if (ImGui::BeginTable("##wh_emb_fields", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthFixed, 210.0f);
				ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				for (int i = 0; i < 3; i++)
				{
					ImGui::PushID(i + 4600);
					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					Ui::InputText("##emb_fn", m_wh_emb_fn[i], sizeof(m_wh_emb_fn[i]), ("Field " + FormatI32(i + 1) + " name").c_str(), -1);
					ImGui::TableNextColumn();
					Ui::InputText("##emb_fv", m_wh_emb_fv[i], sizeof(m_wh_emb_fv[i]), "Field value", -1);
					ImGui::PopID();
				}
				ImGui::EndTable();
			}
			ImGui::Dummy(ImVec2(0, 8));
			if (Ui::Button("Send embed", 112, Ui::ButtonPrimary, 28))
			{
				m_wh_emb_error.clear();
				std::string url = Trimmed(m_wh_url);
				S_HookEmbed embed;
				embed.m_title = Trimmed(m_wh_emb_title);
				embed.m_desc = Trimmed(m_wh_emb_desc);
				embed.m_footer = Trimmed(m_wh_emb_footer);
				embed.m_thumb = Trimmed(m_wh_emb_thumb);
				std::string hex = Trimmed(m_wh_emb_color);
				if (!hex.empty() && hex[0] == '#') hex.erase(0, 1);
				try { if (!hex.empty()) embed.m_color = (int)std::stoul(hex, nullptr, 16); } catch (...) { embed.m_color = -1; }
				if (embed.m_color > 0xFFFFFF) embed.m_color = 0xFFFFFF;
				for (int i = 0; i < 3; i++)
				{
					std::string name = Trimmed(m_wh_emb_fn[i]);
					std::string value = Trimmed(m_wh_emb_fv[i]);
					if (name.empty() && value.empty()) continue;
					S_HookField field;
					field.m_name = name;
					field.m_value = value;
					embed.m_fields.push_back(field);
				}
				if (!C_Webhooks::ValidUrl(url)) m_wh_emb_error = "Select a saved webhook or paste a URL";
				else if (embed.m_title.empty() && embed.m_desc.empty() && embed.m_fields.empty()) m_wh_emb_error = "Add a title, description or field";
				else
				{
					std::string error;
					if (hooks->SendEmbed(url, embed, error)) m_wh_emb_error = "Sent";
					else m_wh_emb_error = error;
				}
			}
			if (!m_wh_emb_error.empty()) Ui::Tiny(m_wh_emb_error.c_str());
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			DrawUiWebhookRail();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiWebhooksFile()
	{
		C_Webhooks* hooks = m_store.Webhooks();
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##wh_file_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##wh_file_card");
			Ui::CardHeader("Send a file", "Attach any file to the selected webhook");
			Ui::FieldLabel("WEBHOOK");
			DrawUiWebhookPicker("wh_file_pick");
			ImGui::Dummy(ImVec2(0, 8));
			Ui::FieldLabel("FILE");
			float file_width = ImGui::GetContentRegionAvail().x - 106.0f;
			Ui::InputText("wh_file", m_wh_file, sizeof(m_wh_file), "C:\\path\\to\\file", file_width > 120.0f ? file_width : 120.0f, true);
			ImGui::SameLine(0, 6);
			if (Ui::Button("Browse", 96, Ui::ButtonSubtle, 26))
			{
				std::string path;
				if (PickSingleFile(path)) strncpy_s(m_wh_file, path.c_str(), sizeof(m_wh_file) - 1);
			}
			ImGui::Dummy(ImVec2(0, 6));
			Ui::FieldLabel("TEXT");
			Ui::InputText("wh_file_text", m_wh_file_text, sizeof(m_wh_file_text), "Optional message with the file", -1);
			ImGui::Dummy(ImVec2(0, 8));
			if (Ui::Button("Send file", 100, Ui::ButtonPrimary, 28, m_wh_file_busy))
			{
				m_wh_file_error.clear();
				std::string url = Trimmed(m_wh_url);
				std::string path = Trimmed(m_wh_file);
				if (!C_Webhooks::ValidUrl(url)) m_wh_file_error = "Select a saved webhook or paste a URL";
				else if (path.empty()) m_wh_file_error = "Pick a file first";
				else
				{
					m_wh_file_busy = true;
					std::string text = Trimmed(m_wh_file_text);
					std::thread([this, hooks, url, path, text]() { std::string error; if (hooks->SendHookFile(url, path, text, error)) m_wh_file_error = "Sent"; else m_wh_file_error = error; m_wh_file_busy = false; }).detach();
				}
			}
			if (!m_wh_file_error.empty()) Ui::Tiny(m_wh_file_error.c_str());
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			DrawUiWebhookRail();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiWebhooksJson()
	{
		C_Webhooks* hooks = m_store.Webhooks();
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##wh_json_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##wh_json_card");
			Ui::CardHeader("Raw JSON", "Sent exactly as written");
			Ui::FieldLabel("WEBHOOK");
			DrawUiWebhookPicker("wh_json_pick");
			ImGui::Dummy(ImVec2(0, 8));
			Ui::HelpText("Use this for payloads the builder does not cover, for example components, polls or allowed mentions.");
			Ui::FieldLabel("PAYLOAD");
			MultilineBox("wh_json", m_wh_json, sizeof(m_wh_json), 250);
			ImGui::Dummy(ImVec2(0, 8));
			if (Ui::Button("Send JSON", 104, Ui::ButtonPrimary, 28))
			{
				m_wh_json_error.clear();
				std::string url = Trimmed(m_wh_url);
				if (!C_Webhooks::ValidUrl(url)) m_wh_json_error = "Select a saved webhook or paste a URL";
				else if (Trimmed(m_wh_json).empty()) m_wh_json_error = "Paste a JSON payload";
				else
				{
					std::string error;
					if (hooks->SendJson(url, Trimmed(m_wh_json), error)) m_wh_json_error = "Sent";
					else m_wh_json_error = error;
				}
			}
			if (!m_wh_json_error.empty()) Ui::Tiny(m_wh_json_error.c_str());
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			DrawUiWebhookRail();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiWebhooksManage()
	{
		C_Webhooks* hooks = m_store.Webhooks();
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##wh_manage_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##wh_identity");
			Ui::CardHeader("Change webhook identity", "Rename it or replace the avatar Discord shows");
			Ui::FieldLabel("WEBHOOK");
			DrawUiWebhookPicker("wh_mod_pick");
			ImGui::Dummy(ImVec2(0, 8));
			Ui::FieldLabel("NEW NAME");
			Ui::InputText("wh_mod_name", m_wh_mod_name, sizeof(m_wh_mod_name), "Leave empty to keep current", -1);
			ImGui::Dummy(ImVec2(0, 6));
			Ui::FieldLabel("NEW AVATAR URL");
			Ui::InputText("wh_mod_avatar", m_wh_mod_avatar, sizeof(m_wh_mod_avatar), "Image URL, optional", -1);
			ImGui::Dummy(ImVec2(0, 8));
			if (Ui::Button("Apply changes", 118, Ui::ButtonPrimary, 28))
			{
				m_wh_mod_error.clear();
				std::string url = Trimmed(m_wh_url);
				if (!C_Webhooks::ValidUrl(url)) m_wh_mod_error = "Select a saved webhook or paste a URL";
				else if (Trimmed(m_wh_mod_name).empty() && Trimmed(m_wh_mod_avatar).empty()) m_wh_mod_error = "Enter a name or avatar URL";
				else
				{
					std::string error;
					if (hooks->ModifyHook(url, m_wh_mod_name, m_wh_mod_avatar, error))
					{
						memset(m_wh_mod_name, 0, sizeof(m_wh_mod_name));
						memset(m_wh_mod_avatar, 0, sizeof(m_wh_mod_avatar));
						m_wh_info_ok = false;
						m_wh_mod_error = "Saved";
					}
					else m_wh_mod_error = error;
				}
			}
			if (!m_wh_mod_error.empty()) Ui::Tiny(m_wh_mod_error.c_str());
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##wh_delete");
			Ui::CardHeader("Delete webhook", "Removes it from Discord, not just this config");
			Ui::Callout("This cannot be undone. Messages already sent stay in the channel.", true);
			ImGui::Dummy(ImVec2(0, 6));
			if (Ui::Button("Delete webhook", 130, Ui::ButtonDanger, 28))
			{
				m_wh_del_error.clear();
				std::string url = Trimmed(m_wh_url);
				if (!C_Webhooks::ValidUrl(url)) m_wh_del_error = "Select a saved webhook or paste a URL";
				else
				{
					std::string error;
					if (hooks->DeleteHook(url, error)) { m_wh_info_ok = false; m_wh_del_error = "Deleted from Discord"; }
					else m_wh_del_error = error;
				}
			}
			if (!m_wh_del_error.empty()) Ui::Tiny(m_wh_del_error.c_str());
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			DrawUiWebhookRail();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiCleaner()
	{
		C_Cleaner* cleaner = m_store.Cleaner();
		auto& entries = m_store.Spammer()->Entries();
		auto channels = CleanerChannels();
		auto& items = cleaner->Items();
		const char* hour_labels[] = { "Any time", "Last hour", "Last 6 hours", "Last day", "Last week", "Last month" };
		int hour_values[] = { 0, 1, 6, 24, 168, 720 };
		if (m_clean_hours_index < 0 || m_clean_hours_index > 5) m_clean_hours_index = 0;
		auto push_state = [this, &hour_values]() {
			m_store.SetCleanerState(m_clean_guild_id, m_clean_channel_id, hour_values[m_clean_hours_index], m_filter.m_limit, Trimmed(m_clean_text), m_filter.m_only_text);
			m_store_dirty = true;
		};
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##clean_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			{
				ImVec2 p = ImGui::GetCursorScreenPos();
				float w = ImGui::GetContentRegionAvail().x;
				ImDrawList* d = ImGui::GetWindowDrawList();
				d->AddRectFilled(p, ImVec2(p.x + w, p.y + 46), IM_COL32(38, 24, 26, 255), 5.0f);
				d->AddRect(p, ImVec2(p.x + w, p.y + 46), IM_COL32(92, 44, 48, 255), 5.0f);
				d->AddCircleFilled(ImVec2(p.x + 17, p.y + 23), 7.0f, IM_COL32(58, 31, 34, 255));
				d->AddText(ImVec2(p.x + 13, p.y + 17), Ui::Red, "!");
				d->AddText(ImVec2(p.x + 34, p.y + 8), Ui::Red, "Deletion is permanent.");
				if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 34, p.y + 25), Ui::Text2, m_ui_clean_dry ? "Dry run is on, so scanning finds messages without removing anything." : "Dry run is off. The delete button removes the picked messages.");
				ImGui::Dummy(ImVec2(0, 50));
			}
			Ui::BeginCard("##clean_scope");
			Ui::CardHeader("Scope", "Narrow the search before scanning");
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
			if (ImGui::BeginTable("##clean_form", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::FieldLabel("SERVER");
				{
					std::vector<std::string> keep;
					std::vector<const char*> labels;
					keep.push_back("All servers");
					for (auto& entry : entries) keep.push_back(entry.m_guild.m_name);
					keep.push_back("DMs");
					for (auto& label : keep) labels.push_back(label.c_str());
					if (m_clean_guild_index >= (int)labels.size()) m_clean_guild_index = 0;
					if (Ui::Combo("clean_guild", &m_clean_guild_index, labels.data(), (int)labels.size(), 0))
					{
						m_clean_guild_id = "all";
						if (m_clean_guild_index > 0)
						{
							if ((size_t)(m_clean_guild_index - 1) < entries.size()) m_clean_guild_id = entries[(size_t)m_clean_guild_index - 1].m_guild.m_id;
							else m_clean_guild_id = "dm";
						}
						m_clean_channel_index = 0;
						m_clean_channel_id = "all";
						push_state();
					}
				}
				ImGui::TableNextColumn();
				Ui::FieldLabel("CHANNEL");
				{
					std::vector<std::string> keep;
					std::vector<const char*> labels;
					keep.push_back("All channels");
					for (auto& channel : channels) keep.push_back("#" + channel.m_name);
					for (auto& label : keep) labels.push_back(label.c_str());
					if (m_clean_channel_index >= (int)labels.size()) m_clean_channel_index = 0;
					if (Ui::Combo("clean_channel", &m_clean_channel_index, labels.data(), (int)labels.size(), 0))
					{
						m_clean_channel_id = "all";
						if (m_clean_channel_index > 0 && (size_t)(m_clean_channel_index - 1) < channels.size()) m_clean_channel_id = channels[(size_t)m_clean_channel_index - 1].m_id;
						push_state();
					}
				}
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::FieldLabel("CONTAINS TEXT");
				ImGui::SetNextItemWidth(-1);
				if (ImGui::InputTextWithHint("##clean_text", "Optional word or phrase", m_clean_text, sizeof(m_clean_text))) push_state();
				ImGui::TableNextColumn();
				Ui::FieldLabel("AGE");
				if (Ui::Combo("clean_hours", &m_clean_hours_index, hour_labels, 6, 0)) push_state();
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::FieldLabel("MAX MESSAGES");
				ImGui::SetNextItemWidth(110);
				ImGui::InputInt("##clean_limit", &m_filter.m_limit, 0, 0);
				if (m_filter.m_limit < 10) m_filter.m_limit = 10;
				if (m_filter.m_limit > 500) m_filter.m_limit = 500;
				if (ImGui::IsItemDeactivatedAfterEdit()) push_state();
				ImGui::Dummy(ImVec2(0, 3));
				bool only = m_filter.m_only_text;
				if (Ui::Check("Only messages with text", &only)) { m_filter.m_only_text = only; push_state(); }
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
			ImGui::Dummy(ImVec2(0, 6));
			Ui::Divider();
			{
				if (m_clean_busy)
				{
					Ui::Pill(("Scanning " + FormatI32(m_clean_done.load())).c_str(), Ui::PillAmber);
					ImGui::SameLine(0, 8);
					if (g_font_small) ImGui::TextDisabled("Reading channel history...");
				}
				else
				{
					if (Ui::Button("Scan messages", 118, Ui::ButtonPrimary, 28))
					{
						m_filter.m_text = Trimmed(m_clean_text);
						m_filter.m_hours = hour_values[m_clean_hours_index];
						m_ui_clean_armed = false;
						RefreshCleaner();
					}
					ImGui::SameLine(0, 8);
					if (Ui::Button("Clear results", 96, Ui::ButtonQuiet, 28)) { cleaner->Clear(); m_ui_clean_armed = false; }
					if (!m_clean_error.empty()) { ImGui::SameLine(0, 10); if (g_font_small) ImGui::TextDisabled("%s", m_clean_error.c_str()); }
				}
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##clean_results");
			{
				float avail = ImGui::GetContentRegionAvail().x;
				std::string picked = FormatU64(cleaner->PickedCount()) + " picked";
				ImVec2 head = ImGui::GetCursorScreenPos();
				Ui::CardHeader("Results", (FormatU64(items.size()) + " messages / " + picked).c_str());
				ImGui::SetCursorScreenPos(ImVec2(head.x + avail - 146, head.y + 5));
				if (Ui::Button("Select all", 68, Ui::ButtonQuiet, 22)) cleaner->PickAll(true);
				ImGui::SameLine(0, 6);
				if (Ui::Button("Invert", 66, Ui::ButtonQuiet, 22)) { for (auto& item : items) item.m_picked = !item.m_picked; m_ui_clean_armed = false; }
				ImGui::SetCursorScreenPos(ImVec2(head.x, head.y + 48));
			}
			if (items.empty())
			{
				Ui::Empty("No messages yet", "Pick a server or DM, then scan your messages.");
			}
			else
			{
				ImGui::BeginChild("##clean_list", ImVec2(0, 300), ImGuiChildFlags_None, ImGuiWindowFlags_None);
				if (ImGui::BeginTable("##clean_rows", 5, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
				{
					ImGui::TableSetupColumn("check", ImGuiTableColumnFlags_WidthFixed, 30.0f);
					ImGui::TableSetupColumn("msg", ImGuiTableColumnFlags_WidthStretch, 1.0f);
					ImGui::TableSetupColumn("chan", ImGuiTableColumnFlags_WidthFixed, 100.0f);
					ImGui::TableSetupColumn("time", ImGuiTableColumnFlags_WidthFixed, 72.0f);
					ImGui::TableSetupColumn("type", ImGuiTableColumnFlags_WidthFixed, 48.0f);
					for (size_t i = 0; i < items.size(); i++)
					{
						auto& item = items[i];
						ImGui::TableNextRow();
						ImGui::TableNextColumn();
						ImGui::PushID((int)i + 4100);
						if (Ui::Check("", &item.m_picked)) m_ui_clean_armed = false;
						ImGui::PopID();
						ImGui::TableNextColumn();
						ImVec2 p = ImGui::GetCursorScreenPos();
						std::string text = item.m_message.m_text.empty() ? "attachment or embed" : item.m_message.m_text;
						ImGui::GetWindowDrawList()->AddText(ImVec2(p.x, p.y + 3), Ui::Text, Short(text, 58).c_str());
						if (g_font_small) ImGui::GetWindowDrawList()->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x, p.y + 20), Ui::Text3, ("id " + item.m_message.m_id).c_str());
						ImGui::Dummy(ImVec2(0, 36));
						ImGui::TableNextColumn();
						ImGui::GetWindowDrawList()->AddText(ImVec2(ImGui::GetCursorScreenPos().x, p.y + 11), Ui::Text3, ("#" + item.m_message.m_channel_name).c_str());
						ImGui::TableNextColumn();
						if (g_font_mono) ImGui::GetWindowDrawList()->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(ImGui::GetCursorScreenPos().x, p.y + 11), Ui::Text3, Ago(item.m_message.m_stamp).c_str());
						ImGui::TableNextColumn();
						ImGui::GetWindowDrawList()->AddText(ImVec2(ImGui::GetCursorScreenPos().x, p.y + 11), Ui::Text3, item.m_message.m_text.empty() ? "file" : "text");
						ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 38));
					}
					ImGui::EndTable();
				}
				ImGui::EndChild();
			}
			ImGui::Dummy(ImVec2(0, 4));
			Ui::Divider();
			{
				size_t picked = cleaner->PickedCount();
				if (g_font_small) ImGui::TextDisabled("%s shown, deleting keeps 350 ms between requests", FormatU64(items.size()).c_str());
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::SameLine(0, 0);
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + w - 178);
				if (m_clean_deleting)
				{
					Ui::Pill("Deleting...", Ui::PillRed);
				}
				else
				{
					bool blocked = picked == 0 || m_ui_clean_dry;
					std::string label = m_ui_clean_armed ? ("Confirm delete (" + FormatU64(picked) + ")") : ("Delete selected (" + FormatU64(picked) + ")");
					if (Ui::Button(label.c_str(), 178, Ui::ButtonDanger, 28, blocked))
					{
						if (m_ui_clean_confirm && !m_ui_clean_armed) m_ui_clean_armed = true;
						else { m_ui_clean_armed = false; DeleteCleaner(); }
					}
				}
			}
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##clean_safety");
			{
				float avail = ImGui::GetContentRegionAvail().x;
				ImVec2 head = ImGui::GetCursorScreenPos();
				Ui::CardHeader("Safety", "");
				ImGui::SetCursorScreenPos(ImVec2(head.x + avail - 74, head.y + 7));
				Ui::Pill(m_ui_clean_dry ? "Dry run" : "Live", m_ui_clean_dry ? Ui::PillAmber : Ui::PillRed);
				ImGui::SetCursorScreenPos(ImVec2(head.x, head.y + 44));
			}
			Ui::ToggleRow("clean_dry", "Dry run", "Scan and show, never delete.", &m_ui_clean_dry);
			Ui::Divider();
			Ui::KeyValue("Own messages", "Only this account", true);
			if (Ui::ToggleRow("clean_confirm", "Confirm before delete", "Click twice to remove a batch.", &m_ui_clean_confirm)) m_ui_clean_armed = false;
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##clean_summary");
			Ui::CardHeader("Summary", "");
			{
				u64 oldest = 0;
				size_t files = 0;
				for (auto& item : items)
				{
					if (item.m_message.m_text.empty()) files++;
					if (oldest == 0 || (item.m_message.m_stamp > 0 && item.m_message.m_stamp < oldest)) oldest = item.m_message.m_stamp;
				}
				Ui::KeyValue("Matched", FormatU64(items.size()).c_str(), true);
				Ui::KeyValue("Picked", FormatU64(cleaner->PickedCount()).c_str(), true);
				Ui::KeyValue("Files", FormatU64(files).c_str(), true);
				Ui::KeyValue("Oldest", oldest ? Ago(oldest).c_str() : "-", true);
				Ui::KeyValue("Est. time", (FormatI32((int)(cleaner->PickedCount() * 350 / 1000)) + " sec").c_str(), true);
			}
			Ui::Divider();
			if (m_ui_clean_dry) Ui::Tiny("Turn off dry run to enable deletion.");
			else Ui::Tiny("Delete from the results footer.");
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##clean_risk");
			Ui::CardHeader("Risk", "");
			{
				ImVec2 p = ImGui::GetCursorScreenPos();
				float w = ImGui::GetContentRegionAvail().x;
				ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + w, p.y + 84), IM_COL32(38, 24, 26, 255), 4.0f);
				ImGui::GetWindowDrawList()->AddRect(p, ImVec2(p.x + w, p.y + 84), IM_COL32(92, 44, 48, 255), 4.0f);
				if (g_font_small)
				{
					ImGui::GetWindowDrawList()->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 11, p.y + 9), Ui::Text2, "Old messages and pinned posts may be");
					ImGui::GetWindowDrawList()->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 11, p.y + 24), Ui::Text2, "rate limited per channel.");
					ImGui::GetWindowDrawList()->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x + 11, p.y + 44), Ui::Text2, "The cleaner stops when Discord asks it to.");
				}
				ImGui::Dummy(ImVec2(0, 88));
			}
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::CheckAllTokens()
	{
		if (m_check_busy) return;
		auto accounts = m_store.Accounts();
		if (accounts.empty()) { m_check_error = "No saved accounts"; return; }
		m_check_busy = true;
		m_check_error.clear();
		m_check_done = 0;
		std::thread([this, accounts]() {
			std::vector<std::string> tokens;
			for (auto& account : accounts) tokens.push_back(account.m_token);
			m_checker.CheckAll(tokens, &m_check_done);
			m_check_busy = false;
		}).detach();
	}

	void C_App::DrawUiChecker()
	{
		auto rows = m_checker.Rows();
		size_t alive = 0, dead = 0, twofa = 0;
		for (auto& row : rows)
		{
			if (row.m_info.m_status == "alive") alive++;
			else dead++;
			if (row.m_info.m_mfa) twofa++;
		}
		{
			float w = (ImGui::GetContentRegionAvail().x - 36.0f) / 4.0f;
			ImVec2 start = ImGui::GetCursorScreenPos();
			for (int i = 0; i < 4; i++)
			{
				ImVec2 p = ImVec2(start.x + i * (w + 12.0f), start.y);
				ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + w, p.y + 68), Ui::Panel, 5.0f);
				ImGui::GetWindowDrawList()->AddRect(p, ImVec2(p.x + w, p.y + 68), Ui::Line, 5.0f);
				if (i == 0) DrawStat(p, w, "Alive", FormatU64(alive), rows.empty() ? "no results yet" : FormatU64(alive * 100 / rows.size()) + "% of checked", Ui::Green);
				else if (i == 1) DrawStat(p, w, "Dead", FormatU64(dead), rows.empty() ? "nothing checked" : "invalid or locked", Ui::Red);
				else if (i == 2) DrawStat(p, w, "2FA", FormatU64(twofa), "password required", 0);
				else DrawStat(p, w, "Checked", FormatU64(rows.size()), m_check_busy ? "checking now" : "last run", 0);
			}
			ImGui::Dummy(ImVec2(0, 80));
		}
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##check_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			Ui::BeginCard("##check_tokens");
			{
				float avail = ImGui::GetContentRegionAvail().x;
				ImVec2 head = ImGui::GetCursorScreenPos();
				Ui::CardHeader("Tokens", "Masked until copied");
				ImGui::SetCursorScreenPos(ImVec2(head.x + avail - 144, head.y + 5));
				if (Ui::Button("Copy report", 76, Ui::ButtonQuiet, 22))
				{
					std::string all;
					for (auto& row : rows) all += row.m_info.m_status + " | " + row.m_info.m_name + " | " + row.m_info.m_id + " | " + row.m_short + "\n";
					ImGui::SetClipboardText(all.c_str());
					m_check_error = "Report copied";
				}
				ImGui::SameLine(0, 6);
				if (Ui::Button("Clear", 62, Ui::ButtonQuiet, 22)) { m_checker.Clear(); m_check_error.clear(); }
				ImGui::SetCursorScreenPos(ImVec2(head.x, head.y + 46));
			}
			if (rows.empty())
			{
				Ui::Empty("No tokens checked", "Paste a token below or check all saved accounts.");
			}
			else
			{
				ImGui::BeginChild("##check_list", ImVec2(0, 300), ImGuiChildFlags_None, ImGuiWindowFlags_None);
				if (ImGui::BeginTable("##check_rows", 6, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
				{
					ImGui::TableSetupColumn("acc", ImGuiTableColumnFlags_WidthStretch, 1.0f);
					ImGui::TableSetupColumn("tok", ImGuiTableColumnFlags_WidthFixed, 104.0f);
					ImGui::TableSetupColumn("state", ImGuiTableColumnFlags_WidthFixed, 90.0f);
					ImGui::TableSetupColumn("2fa", ImGuiTableColumnFlags_WidthFixed, 54.0f);
					ImGui::TableSetupColumn("nitro", ImGuiTableColumnFlags_WidthFixed, 58.0f);
					ImGui::TableSetupColumn("act", ImGuiTableColumnFlags_WidthFixed, 32.0f);
					for (size_t i = 0; i < rows.size(); i++)
					{
						auto& row = rows[i];
						bool ok = row.m_info.m_status == "alive";
						ImGui::TableNextRow();
						ImGui::TableNextColumn();
						ImVec2 p = ImGui::GetCursorScreenPos();
						ImDrawList* d = ImGui::GetWindowDrawList();
						std::string name = row.m_info.m_name.empty() ? "unknown" : row.m_info.m_name;
						d->AddText(ImVec2(p.x, p.y + 2), ok ? Ui::Text : Ui::Text2, name.c_str());
						if (g_font_small) d->AddText(g_font_small, g_font_small->LegacySize, ImVec2(p.x, p.y + 20), Ui::Text3, row.m_info.m_id.empty() ? row.m_info.m_error.c_str() : row.m_info.m_id.c_str());
						ImGui::Dummy(ImVec2(0, 36));
						ImGui::TableNextColumn();
						if (g_font_mono) d->AddText(g_font_mono, g_font_mono->LegacySize, ImVec2(ImGui::GetCursorScreenPos().x, p.y + 12), Ui::Text3, row.m_short.c_str());
						ImGui::TableNextColumn();
						ImU32 col = ok ? Ui::Green : Ui::Red;
						d->AddCircleFilled(ImVec2(ImGui::GetCursorScreenPos().x + 4, p.y + 17), 3.0f, col);
						d->AddText(ImVec2(ImGui::GetCursorScreenPos().x + 12, p.y + 10), col, ok ? "Alive" : Short(row.m_info.m_status.empty() ? "Dead" : row.m_info.m_status, 9).c_str());
						ImGui::TableNextColumn();
						d->AddText(ImVec2(ImGui::GetCursorScreenPos().x, p.y + 10), row.m_info.m_mfa ? Ui::Accent2 : Ui::Text3, row.m_info.m_mfa ? "On" : "Off");
						ImGui::TableNextColumn();
						d->AddText(ImVec2(ImGui::GetCursorScreenPos().x, p.y + 10), Ui::Text3, row.m_info.m_nitro > 0 ? "Yes" : "-");
						ImGui::TableNextColumn();
						ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, p.y + 6));
						ImGui::PushID((int)i + 4400);
						if (Ui::IconButton("##copy", Ui::IconCopy, 24, 12, "Copy account details"))
						{
							std::string all = name + " (" + row.m_info.m_id + ")\n" + row.m_short + "\nmail: " + row.m_info.m_email + (row.m_info.m_verified ? " [verified]" : " [unverified]") + "\nphone: " + row.m_info.m_phone + (row.m_info.m_mfa ? " [2fa]" : " [no 2fa]") + "\nnitro: " + FormatI32(row.m_info.m_nitro) + "\nlocale: " + row.m_info.m_locale;
							if (!row.m_info.m_error.empty()) all += "\nerror: " + row.m_info.m_error;
							ImGui::SetClipboardText(all.c_str());
							m_check_error = "Copied " + name;
						}
						ImGui::PopID();
					}
					ImGui::EndTable();
				}
				ImGui::EndChild();
			}
			ImGui::Dummy(ImVec2(0, 4));
			Ui::Divider();
			{
				if (m_check_busy) Ui::Pill(("Checking " + FormatI32(m_check_done.load()) + " / " + FormatI32((int)m_store.Accounts().size())).c_str(), Ui::PillAmber);
				else if (g_font_small) ImGui::TextDisabled("%s alive, %s dead", FormatU64(alive).c_str(), FormatU64(dead).c_str());
				if (!m_check_error.empty()) { ImGui::SameLine(0, 10); if (g_font_small) ImGui::TextDisabled("%s", m_check_error.c_str()); }
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##check_add");
			Ui::CardHeader("Check a token", "Nothing is saved unless you add it under Settings");
			{
				Ui::FieldLabel("TOKEN");
				Ui::Password("check_add", m_check_add, sizeof(m_check_add), "Paste a token, then check", &m_ui_check_show, -1);
				ImGui::Dummy(ImVec2(0, 6));
				if (m_check_busy) Ui::Pill("Checking...", Ui::PillAmber);
				else if (Ui::Button("Check one", 100, Ui::ButtonPrimary, 28))
				{
					std::string token = Trimmed(m_check_add);
					if (token.empty()) m_check_error = "Empty token";
					else
					{
						m_check_busy = true;
						m_check_error.clear();
						m_check_done = 0;
						std::thread([this, token]() {
							S_TokenRow row;
							m_checker.Check(token, row);
							m_check_error = row.m_info.m_name.empty() ? row.m_info.m_status + " " + row.m_info.m_error : row.m_info.m_name + " is " + row.m_info.m_status;
							m_check_busy = false;
						}).detach();
					}
				}
				Ui::HelpText("Each token is checked once with a 350 ms gap. A 2FA token is marked locked instead of retried.");
			}
			Ui::EndCard();
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##check_summary");
			Ui::CardHeader("Summary", "");
			Ui::KeyValue("Checked", FormatU64(rows.size()).c_str(), true);
			Ui::KeyValue("Alive", FormatU64(alive).c_str(), true);
			Ui::KeyValue("Dead", FormatU64(dead).c_str(), true);
			Ui::KeyValue("2FA locked", FormatU64(twofa).c_str(), true);
			Ui::Divider();
			if (m_check_busy) { ImGui::BeginDisabled(); Ui::Button("Checking...", 0, Ui::ButtonPrimary, 28); ImGui::EndDisabled(); }
			else if (Ui::Button("Check all tokens", 0, Ui::ButtonPrimary, 28)) CheckAllTokens();
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##check_export");
			Ui::CardHeader("Export", "");
			Ui::HelpText("Copy alive tokens only, or the full result table.");
			ImGui::Dummy(ImVec2(0, 4));
			{
				float bw = (ImGui::GetContentRegionAvail().x - 6) * 0.5f;
				if (Ui::Button("Alive only", bw, Ui::ButtonNormal, 26))
				{
					std::string text;
					for (auto& row : rows) if (row.m_info.m_status == "alive") text += row.m_info.m_name + " | " + row.m_info.m_id + " | " + row.m_short + "\n";
					ImGui::SetClipboardText(text.c_str());
					m_check_error = text.empty() ? "Nothing alive to copy" : "Alive tokens copied";
				}
				ImGui::SameLine(0, 6);
				if (Ui::Button("All results", bw, Ui::ButtonNormal, 26))
				{
					std::string text;
					for (auto& row : rows) text += row.m_info.m_status + " | " + row.m_info.m_name + " | " + row.m_info.m_id + " | mail " + row.m_info.m_email + " | 2fa " + (row.m_info.m_mfa ? "yes" : "no") + "\n";
					ImGui::SetClipboardText(text.c_str());
					m_check_error = text.empty() ? "Nothing to copy" : "Results copied";
				}
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##check_2fa");
			Ui::CardHeader("About 2FA", "");
			Ui::HelpText("A 2FA token needs a password or TOTP code to log in. The checker marks it locked instead of retrying.");
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiRaid()
	{
		const char* raid_tabs[] = { "Threads", "Ring", "Group DM" };
		Ui::TabBar("raid_tabs", raid_tabs, 3, &m_ui_raid_tab);
		ImGui::Dummy(ImVec2(0, 12));
		if (m_ui_raid_tab == 0)
		{
			Ui::Banner("This creates public content.", "Threads and messages cannot be recalled by the tool. Confirm the channel and account before starting.");
			ImGui::Dummy(ImVec2(0, 10));
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
			if (ImGui::BeginTable("##raid_thread_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
				ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::BeginCard("##raid_threads");
				Ui::CardHeader("Thread raid", "Create threads with an initial message");
				{
					Ui::FieldLabel("CHANNEL ID");
					Ui::InputText("raid_channel", m_raid_channel, sizeof(m_raid_channel), "Parent text channel id", -1, true);
					ImGui::Dummy(ImVec2(0, 6));
					Ui::FieldLabel("THREAD NAME");
					Ui::InputText("raid_name", m_raid_name, sizeof(m_raid_name), "Thread name, number is appended", -1);
					ImGui::Dummy(ImVec2(0, 6));
					Ui::FieldLabel("FIRST MESSAGE");
					MultilineBox("raid_text", m_raid_text, sizeof(m_raid_text), 62);
					ImGui::Dummy(ImVec2(0, 6));
					ImGui::BeginGroup();
					Ui::FieldLabel("COUNT");
					ImGui::SetNextItemWidth(100);
					ImGui::InputInt("##raid_count", &m_raid_count, 0, 0);
					if (m_raid_count < 1) m_raid_count = 1;
					if (m_raid_count > 20) m_raid_count = 20;
					ImGui::EndGroup();
					ImGui::SameLine(0, 10);
					ImGui::BeginGroup();
					Ui::FieldLabel("ARCHIVE");
					static int archive_index = 1;
					const char* archives[] = { "1 hour", "24 hours", "3 days", "7 days" };
					Ui::Combo("raid_archive", &archive_index, archives, 4, 160);
					ImGui::EndGroup();
					ImGui::SameLine(0, 10);
					ImGui::BeginGroup();
					Ui::FieldLabel("TYPE");
					bool priv = m_raid_private;
					if (Ui::Check("Private", &priv)) m_raid_private = priv;
					ImGui::EndGroup();
					int archive_values[] = { 60, 1440, 4320, 10080 };
					ImGui::Dummy(ImVec2(0, 6));
					Ui::Divider();
					if (m_raid_busy)
					{
							Ui::Pill(("Creating " + FormatI32(m_raid_done.load()) + " / " + FormatI32(m_raid_count)).c_str(), Ui::PillAmber);
						if (!m_raid_error.empty()) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_raid_error.c_str()); }
					}
					else if (Ui::Button("Start thread raid", 170, Ui::ButtonDanger, 28))
					{
						std::string channel = Trimmed(m_raid_channel);
						std::string name = Trimmed(m_raid_name);
						std::string text = m_raid_text;
						int count = m_raid_count;
						int archive = archive_values[archive_index < 0 || archive_index > 3 ? 1 : archive_index];
						int type = m_raid_private ? 12 : 11;
						if (channel.empty() || name.empty()) m_raid_error = "Need channel id and thread name";
						else
						{
							m_raid_busy = true;
							m_raid_done = 0;
							m_raid_error.clear();
							std::shared_ptr<C_DiscordClient> client = ActionClient(m_raid_account);
							std::thread([this, client, channel, name, text, count, archive, type]() {
								int made = 0;
								for (int i = 0; i < count; i++)
								{
									std::string error, thread;
									std::string item = name;
									if (count > 1) item += " " + FormatI32(i + 1);
									if (client->CreateThread(channel, item, archive, type, error, &thread) && !thread.empty())
									{
										made++;
										if (!Trimmed(text).empty()) { std::string send_error; client->SendText(thread, text, send_error); }
									}
									else m_raid_error = error;
									m_raid_done++;
									std::this_thread::sleep_for(std::chrono::milliseconds(900));
								}
								m_raid_error = made ? "Made " + FormatI32(made) : m_raid_error;
								m_raid_busy = false;
							}).detach();
						}
					}
					if (!m_raid_error.empty() && !m_raid_busy) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_raid_error.c_str()); }
				}
				Ui::EndCard();
				ImGui::TableNextColumn();
				ImGui::Dummy(ImVec2(16, 1));
				ImGui::TableNextColumn();
				Ui::BeginCard("##raid_before");
				Ui::CardHeader("Before you start", "");
				Ui::Callout("Thread creation is rate-limited per guild. Exceeding it returns 429 and can mute the account.", true);
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##raid_tip");
				Ui::CardHeader("Threads", "");
				Ui::HelpText("A thread is created in the parent channel, then the first message is posted inside it. Name numbers are appended when count is above one.");
				Ui::EndCard();
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
		}
		else if (m_ui_raid_tab == 1)
		{
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
			if (ImGui::BeginTable("##raid_ring_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
				ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::BeginCard("##raid_ring");
				Ui::CardHeader("Ring", "Repeatedly call one user across DMs");
				{
					Ui::FieldLabel("VOICE CHANNEL ID");
					Ui::InputText("ring_channel", m_ring_channel, sizeof(m_ring_channel), "Channel used for the group call", -1, true);
					ImGui::Dummy(ImVec2(0, 6));
					Ui::FieldLabel("TARGET USER IDS");
					Ui::InputText("ring_users", m_ring_users, sizeof(m_ring_users), "Comma separated, empty for everyone in the call", -1, true);
					ImGui::Dummy(ImVec2(0, 6));
					ImGui::BeginGroup();
					Ui::FieldLabel("TIMES");
					ImGui::SetNextItemWidth(100);
					ImGui::InputInt("##ring_count", &m_ring_count, 0, 0);
					if (m_ring_count < 1) m_ring_count = 1;
					if (m_ring_count > 30) m_ring_count = 30;
					ImGui::EndGroup();
					ImGui::SameLine(0, 12);
					ImGui::BeginGroup();
					Ui::FieldLabel("DELAY");
					ImGui::SetNextItemWidth(120);
					ImGui::InputInt("##ring_delay", &m_ring_delay, 0, 0);
					if (m_ring_delay < 1000) m_ring_delay = 1000;
					if (m_ring_delay > 20000) m_ring_delay = 20000;
					ImGui::EndGroup();
					ImGui::Dummy(ImVec2(0, 6));
					Ui::Divider();
					if (m_ring_busy)
					{
							Ui::Pill(("Ringing " + FormatI32(m_ring_done.load()) + " / " + FormatI32(m_ring_count)).c_str(), Ui::PillAmber);
						ImGui::SameLine(0, 8);
						if (Ui::Button("Stop", 70, Ui::ButtonDanger, 24)) m_ring_done = m_ring_count;
					}
					else if (Ui::Button("Start ring", 150, Ui::ButtonDanger, 28))
					{
						std::string channel = Trimmed(m_ring_channel);
						std::vector<std::string> users = SplitIds(m_ring_users);
						int count = m_ring_count;
						int delay = m_ring_delay;
						if (channel.empty()) m_ring_error = "Need voice channel id";
						else
						{
							m_ring_busy = true;
							m_ring_done = 0;
							m_ring_error.clear();
							std::shared_ptr<C_DiscordClient> client = ActionClient(m_raid_account);
							C_Tracker* tracker = m_store.Tracker();
							std::thread([this, client, tracker, channel, users, count, delay]() {
								int ok = 0;
								C_Gateway* gw = tracker->Gateway();
								if (!gw->Running()) gw->Start();
								if (!gw->WaitLive(10000)) { m_ring_error = "Gateway not live, ring needs it for the call"; m_ring_done = count; m_ring_busy = false; return; }
								gw->SendVoice("", channel, false, false, false, false);
								std::string vg, vc;
								for (int i = 0; i < 50 && vc.empty(); i++) { std::this_thread::sleep_for(std::chrono::milliseconds(100)); gw->SelfVoice(vg, vc); }
								if (vc != channel) { gw->SendVoice("", "", false, false, false, false); m_ring_error = vc.empty() ? "Call join timed out" : "Call join failed"; m_ring_done = count; m_ring_busy = false; return; }
								for (int i = 0; i < count && m_ring_done < count; i++)
								{
									std::string error;
									if (client->RingCall(channel, users, error)) ok++;
									else m_ring_error = error;
									m_ring_done++;
									for (int left = 0; left < delay / 100 && m_ring_done < count; left++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
								}
								gw->SendVoice("", "", false, false, false, false);
								if (m_ring_error.empty()) m_ring_error = "Rang " + FormatI32(ok);
								m_ring_busy = false;
							}).detach();
						}
					}
					if (!m_ring_error.empty() && !m_ring_busy) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_ring_error.c_str()); }
				}
				Ui::EndCard();
				ImGui::TableNextColumn();
				ImGui::Dummy(ImVec2(16, 1));
				ImGui::TableNextColumn();
				Ui::BeginCard("##ring_warn");
				Ui::CardHeader("Reality check", "");
				Ui::Callout("Discord rate-limits calls aggressively. A ring longer than 10-15 attempts usually ends in 429 or a locked account.", true);
				Ui::EndCard();
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
		}
		else
		{
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
			if (ImGui::BeginTable("##raid_group_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
				ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::BeginCard("##raid_group");
				Ui::CardHeader("Group DM", "Create groups and add members");
				{
					Ui::FieldLabel("RECIPIENTS");
					MultilineBox("gdm_users", m_gdm_users, sizeof(m_gdm_users), 62);
					ImGui::Dummy(ImVec2(0, 6));
					Ui::FieldLabel("FIRST MESSAGE");
					Ui::InputText("gdm_text", m_gdm_text, sizeof(m_gdm_text), "Optional message", -1);
					ImGui::Dummy(ImVec2(0, 6));
					Ui::FieldLabel("GROUPS");
					ImGui::SetNextItemWidth(110);
					ImGui::InputInt("##gdm_count", &m_gdm_count, 0, 0);
					if (m_gdm_count < 1) m_gdm_count = 1;
					if (m_gdm_count > 20) m_gdm_count = 20;
					ImGui::Dummy(ImVec2(0, 6));
					Ui::Divider();
					if (m_gdm_busy)
					{
							Ui::Pill(("Creating " + FormatI32(m_gdm_done.load()) + " / " + FormatI32(m_gdm_total.load())).c_str(), Ui::PillAmber);
						ImGui::SameLine(0, 8);
						if (Ui::Button("Stop", 70, Ui::ButtonDanger, 24)) m_gdm_total = m_gdm_done.load();
					}
					else if (Ui::Button("Create groups", 150, Ui::ButtonDanger, 28))
					{
						std::vector<std::string> users = SplitIds(m_gdm_users);
						std::string me = m_store.MeId();
						for (size_t i = users.size(); i > 0; i--) if (users[i - 1] == me) users.erase(users.begin() + (i - 1));
						std::string text = m_gdm_text;
						int count = m_gdm_count;
						if (users.empty()) m_gdm_error = "Need user ids";
						else if (users.size() > 9) m_gdm_error = "Max 9 users per group";
						else
						{
							m_gdm_busy = true; m_gdm_done = 0; m_gdm_total = count; m_gdm_error.clear();
							std::shared_ptr<C_DiscordClient> client = ActionClient(m_raid_account);
							std::thread([this, client, users, text, count]() {
								std::vector<std::string> made;
								for (int i = 0; i < count && m_gdm_done.load() < m_gdm_total.load(); i++)
								{
									std::string error, id;
									if (client->CreateGroupDM(users, error, &id) && !id.empty())
									{
										bool dup = false;
										for (auto& old : made) if (old == id) dup = true;
										if (!dup) { made.push_back(id); if (!Trimmed(text).empty()) { std::string send_error; client->SendText(id, text, send_error); } }
									}
									else m_gdm_error = error;
									m_gdm_done++;
									std::this_thread::sleep_for(std::chrono::milliseconds(1200));
								}
								m_gdm_made.insert(m_gdm_made.end(), made.begin(), made.end());
								if (m_gdm_made.size() > 40) m_gdm_made.erase(m_gdm_made.begin(), m_gdm_made.begin() + (m_gdm_made.size() - 40));
								m_gdm_error = "Made " + FormatI32((int)made.size());
								m_gdm_busy = false;
							}).detach();
						}
					}
					if (!m_gdm_error.empty() && !m_gdm_busy) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_gdm_error.c_str()); }
				}
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##raid_rename");
				Ui::CardHeader("Rename made groups", (FormatU64(m_gdm_made.size()) + " groups").c_str());
				{
					Ui::FieldLabel("GROUP NAME");
					Ui::InputText("gdm_name", m_gdm_name, sizeof(m_gdm_name), "New name for made groups", -1);
					ImGui::Dummy(ImVec2(0, 6));
					if (m_gdm_made.empty()) Ui::Tiny("Create groups first.");
					else if (Ui::Button("Rename all", 130, Ui::ButtonNormal, 28))
					{
						std::string name = Trimmed(m_gdm_name);
						if (name.empty()) m_gdm_error = "Need a name";
						else
						{
							m_gdm_error.clear();
							std::shared_ptr<C_DiscordClient> client = ActionClient(m_raid_account);
							std::vector<std::string> made = m_gdm_made;
							std::thread([this, client, made, name]() {
								int ok = 0;
								for (auto& id : made) { std::string error; if (client->PatchChannel(id, name, "", error)) ok++; std::this_thread::sleep_for(std::chrono::milliseconds(700)); }
								m_gdm_error = "Renamed " + FormatI32(ok);
							}).detach();
						}
					}
				}
				Ui::EndCard();
				ImGui::TableNextColumn();
				ImGui::Dummy(ImVec2(16, 1));
				ImGui::TableNextColumn();
				Ui::BeginCard("##gdm_note");
				Ui::CardHeader("Note", "");
				Ui::Callout("Users can leave immediately and may report the group. This tool cannot prevent that.");
				Ui::EndCard();
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
		}
	}
	void C_App::DrawUiVoice()
	{
		const char* voice_tabs[] = { "Connection", "Soundboard", "TTS", "Roulette" };
		Ui::TabBar("voice_tabs", voice_tabs, 4, &m_ui_voice_tab);
		ImGui::Dummy(ImVec2(0, 12));
		auto& entries = m_store.Spammer()->Entries();
		std::vector<const char*> guild_names;
		std::vector<std::string> guild_keep;
		guild_names.push_back("Pick server");
		for (auto& entry : entries) guild_keep.push_back(entry.m_guild.m_name);
		for (auto& name : guild_keep) guild_names.push_back(name.c_str());
		C_Gateway* gw = m_store.Tracker()->Gateway();
		std::string live_guild, live_channel;
		gw->SelfVoice(live_guild, live_channel);
		if (m_voip_guild_index == 0 && !live_guild.empty())
		{
			for (size_t i = 0; i < entries.size(); i++)
			{
				if (entries[i].m_guild.m_id == live_guild)
				{
					m_voip_guild_index = (int)i + 1;
					break;
				}
			}
		}
		auto ensure_voice = [this](const std::string& chan, const std::string& guild) -> bool {
			C_Gateway* voice = m_store.Tracker()->Gateway();
			if (!voice->Running())
				voice->Start();
			if (!voice->WaitLive(8000))
			{
				m_sb_error = "Discord gateway is offline";
				return false;
			}
			std::string vg, vc;
			voice->SelfVoice(vg, vc);
			if (vc == chan)
				return true;
			voice->SendVoice(guild, chan, false, false, false, false);
			for (int left = 0; left < 80; left++)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				voice->SelfVoice(vg, vc);
				if (vc == chan)
					return true;
			}
			m_sb_error = "Join the voice channel first";
			return false;
		};
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##voice_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			if (m_ui_voice_tab == 0)
			{
				Ui::BeginCard("##voice_connect");
				Ui::CardHeader("Connect", "One voice session per account");
				{
					Ui::FieldLabel("VOICE CHANNEL ID");
					Ui::InputText("voip_channel", m_voip_channel, sizeof(m_voip_channel), "Channel to sit in", -1, true);
					ImGui::Dummy(ImVec2(0, 8));
					Ui::FieldLabel("RUN AS");
					DrawAccountPicker("##voicerun", m_voice_account);
					ImGui::Dummy(ImVec2(0, 10));
					bool deaf = m_voip_deaf;
					if (Ui::Check("Self deafen", &deaf))
					{
						m_voip_deaf = deaf;
						if (m_voip_on && !live_channel.empty()) gw->SendVoice("", live_channel, m_voip_mute, deaf, m_voip_video, false);
					}
					bool mute = m_voip_mute;
					if (Ui::Check("Self mute", &mute))
					{
						m_voip_mute = mute;
						if (m_voip_on && !live_channel.empty()) gw->SendVoice("", live_channel, mute, m_voip_deaf, m_voip_video, false);
					}
					bool video = m_voip_video;
					if (Ui::Check("Camera", &video))
					{
						m_voip_video = video;
						if (m_voip_on && !live_channel.empty()) gw->SendVoice("", live_channel, m_voip_mute, m_voip_deaf, video, false);
					}
					Ui::HelpText("Sitter mode keeps rejoining the channel if the connection drops.");
				}
				ImGui::Dummy(ImVec2(0, 4));
				Ui::Divider();
				{
					float half = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
					if (m_voip_on)
					{
						if (Ui::Button("Disconnect", half, Ui::ButtonDanger, 28))
						{
							m_voip_on = false;
							gw->SendVoice("", "", m_voip_mute, m_voip_deaf, m_voip_video, false);
							m_voip_state = "stopped";
						}
					}
					else if (Ui::Button("Join channel", half, Ui::ButtonPrimary, 28))
					{
						if (Trimmed(m_voip_channel).empty()) m_voip_state = "set voice channel id";
						else
						{
							C_Tracker* tracker = m_store.Tracker();
							m_voip_on = true;
							m_voip_state = "starting...";
							std::thread([this, tracker]() {
								C_Gateway* gws = tracker->Gateway();
								while (m_voip_on)
								{
									if (!gws->Running()) gws->Start();
									if (!gws->WaitLive(8000))
									{
										m_voip_state = "gateway not live (start tracker)";
										for (int left = 0; left < 50 && m_voip_on; left++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
										continue;
									}
									std::string channel = Trimmed(m_voip_channel);
									if (channel.empty())
									{
										m_voip_state = "set voice channel id";
										for (int left = 0; left < 50 && m_voip_on; left++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
										continue;
									}
									std::string vg, vc;
									gws->SelfVoice(vg, vc);
									if (vc != channel)
									{
										m_voip_state = "joining...";
										gws->SendVoice("", channel, m_voip_mute, m_voip_deaf, m_voip_video, false);
										for (int left = 0; left < 60 && m_voip_on; left++)
										{
											std::this_thread::sleep_for(std::chrono::milliseconds(100));
											gws->SelfVoice(vg, vc);
											if (vc == channel) break;
										}
										m_voip_state = (vc == channel) ? "in voice (sitter)" : "join failed";
									}
									else m_voip_state = "in voice (sitter)";
									for (int left = 0; left < 100 && m_voip_on; left++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
								}
							}).detach();
						}
					}
					ImGui::SameLine(0, 6);
					if (Ui::Button("Refresh state", half, Ui::ButtonNormal, 28)) m_voip_state = live_channel.empty() ? "not in voice" : "in " + live_channel;
					ImGui::Dummy(ImVec2(0, 4));
					Ui::Tiny(m_voip_state.c_str());
				}
				Ui::EndCard();
			}
			else if (m_ui_voice_tab == 1)
			{
				Ui::BeginCard("##voice_sb");
				Ui::CardHeader("Soundboard", "Play a clip in the current voice channel");
				{
					float half = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
					Ui::FieldLabel("SOUND SOURCE");
					ImGui::SameLine(half + 8.0f);
					Ui::FieldLabel("SOUNDS");
					ImGui::BeginGroup();
					if (m_voip_guild_index >= (int)guild_names.size()) m_voip_guild_index = 0;
					Ui::Combo("sb_guild", &m_voip_guild_index, guild_names.data(), (int)guild_names.size(), half);
					ImGui::SameLine(0, 8);
					ImGui::BeginGroup();
					if (m_sb_load_busy) { ImGui::BeginDisabled(); Ui::Button("Loading...", half, Ui::ButtonNormal, 28); ImGui::EndDisabled(); }
					else if (Ui::Button("Load sounds", half, Ui::ButtonNormal, 28))
					{
						if (m_voip_guild_index > 0 && (size_t)(m_voip_guild_index - 1) < entries.size())
						{
							m_sb_load_busy = true;
							std::string gid = entries[m_voip_guild_index - 1].m_guild.m_id;
							std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
							std::thread([this, client, gid]() {
								std::vector<S_Sound> out;
								client->FetchSounds(gid, out);
								m_sb_sounds = out;
								m_sb_load_busy = false;
							}).detach();
						}
					}
					ImGui::EndGroup();
					ImGui::EndGroup();
					ImGui::Dummy(ImVec2(0, 8));
					if (m_sb_sounds.empty()) Ui::Empty("No sounds", "Pick a server and load its soundboard.");
					else
					{
						float cell = (ImGui::GetContentRegionAvail().x - 16.0f) / 3.0f;
						for (size_t i = 0; i < m_sb_sounds.size(); i++)
						{
							if (i % 3 != 0) ImGui::SameLine(0, 8);
							ImGui::PushID((int)i);
							if (Ui::Button(m_sb_sounds[i].m_name.c_str(), cell, m_sb_sound_index == (int)i ? Ui::ButtonPrimary : Ui::ButtonNormal, 30))
							{
								m_sb_sound_index = (int)i;
								std::string chan = Trimmed(m_sb_channel);
								if (chan.empty()) chan = live_channel;
								if (chan.empty()) m_sb_error = "Join voice or set a channel id";
								else
								{
									std::string selected = m_voip_guild_index > 0 && (size_t)(m_voip_guild_index - 1) < entries.size() ? entries[m_voip_guild_index - 1].m_guild.m_id : "";
									std::string gid = chan == live_channel ? live_guild : selected;
									if (gid.empty()) gid = live_guild.empty() ? selected : live_guild;
									std::string source = m_sb_sounds[i].m_guild;
									std::string sound = m_sb_sounds[i].m_id;
									std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
									std::thread([this, client, chan, sound, source, gid, ensure_voice]() {
										if (!ensure_voice(chan, gid)) return;
										std::string error;
										if (!client->PlaySoundboard(chan, sound, source, error)) m_sb_error = error;
										else m_sb_error = "Played";
									}).detach();
								}
							}
							ImGui::PopID();
						}
					}
					ImGui::Dummy(ImVec2(0, 8));
					Ui::Divider();
					Ui::FieldLabel("PLAY IN CHANNEL");
					Ui::InputText("sb_channel", m_sb_channel, sizeof(m_sb_channel), "Voice channel id", -1, true);
					ImGui::Dummy(ImVec2(0, 6));
					ImGui::BeginGroup();
					Ui::FieldLabel("TIMES");
					ImGui::SetNextItemWidth(100);
					ImGui::InputInt("##sb_times", &m_sb_times, 0, 0);
					if (m_sb_times < 1) m_sb_times = 1;
					if (m_sb_times > 100) m_sb_times = 100;
					ImGui::EndGroup();
					ImGui::SameLine(0, 8);
					ImGui::BeginGroup();
					Ui::FieldLabel("DELAY MS");
					ImGui::SetNextItemWidth(120);
					ImGui::InputInt("##sb_delay", &m_sb_delay, 0, 0);
					if (m_sb_delay < 500) m_sb_delay = 500;
					if (m_sb_delay > 10000) m_sb_delay = 10000;
					ImGui::EndGroup();
					ImGui::SameLine(0, 8);
					ImGui::BeginGroup();
					Ui::FieldLabel("ACTION");
					if (m_sb_busy)
					{
						Ui::Pill((FormatI32(m_sb_done.load()) + " / " + FormatI32(m_sb_total.load())).c_str(), Ui::PillAmber);
						ImGui::SameLine(0, 6);
						if (Ui::Button("Stop", 70, Ui::ButtonDanger, 28)) m_sb_total = m_sb_done.load();
					}
					else if (Ui::Button("Start spam", 120, Ui::ButtonPrimary, 28))
					{
						std::string chan = Trimmed(m_sb_channel);
						if (chan.empty()) chan = live_channel;
						std::string sound = m_sb_sound_index >= 0 && (size_t)m_sb_sound_index < m_sb_sounds.size() ? m_sb_sounds[m_sb_sound_index].m_id : "";
						std::string source = m_sb_sound_index >= 0 && (size_t)m_sb_sound_index < m_sb_sounds.size() ? m_sb_sounds[m_sb_sound_index].m_guild : "";
						std::string selected = m_voip_guild_index > 0 && (size_t)(m_voip_guild_index - 1) < entries.size() ? entries[m_voip_guild_index - 1].m_guild.m_id : "";
						std::string gid = chan == live_channel ? live_guild : selected;
						if (gid.empty()) gid = live_guild.empty() ? selected : live_guild;
						int times = m_sb_times, delay = m_sb_delay;
						if (chan.empty()) m_sb_error = "Join voice or set a channel id";
						else if (sound.empty()) m_sb_error = "Load sounds and pick one first";
						else
						{
							m_sb_busy = true; m_sb_done = 0; m_sb_total = times; m_sb_error.clear();
							std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
							std::thread([this, client, chan, sound, source, gid, times, delay, ensure_voice]() {
								if (!ensure_voice(chan, gid)) { m_sb_busy = false; return; }
								int ok = 0;
								for (int i = 0; i < times && m_sb_done.load() < m_sb_total.load(); i++)
								{
									std::string error;
									if (client->PlaySoundboard(chan, sound, source, error)) ok++; else m_sb_error = error;
									m_sb_done++;
									for (int left = 0; left < delay / 100 && m_sb_done.load() < m_sb_total.load(); left++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
								}
								if (m_sb_error.empty()) m_sb_error = "Played " + FormatI32(ok);
								m_sb_busy = false;
							}).detach();
						}
					}
					ImGui::EndGroup();
					if (!m_sb_error.empty()) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_sb_error.c_str()); }
				}
				Ui::EndCard();
			}
			else if (m_ui_voice_tab == 2)
			{
				Ui::BeginCard("##voice_tts");
				Ui::CardHeader("Text to speech", "Speak through the soundboard");
				{
					Ui::FieldLabel("TEXT");
					MultilineBox("tts_text", m_tts_text, sizeof(m_tts_text), 62);
					ImGui::Dummy(ImVec2(0, 6));
					std::vector<const char*> voices;
					for (auto& voice : m_tts_voices) voices.push_back(voice.c_str());
					Ui::FieldLabel("VOICE");
					if (voices.empty()) Ui::Tiny("No SAPI voices installed.");
					else
					{
						if (m_tts_voice >= (int)voices.size()) m_tts_voice = 0;
						Ui::Combo("tts_voice", &m_tts_voice, voices.data(), (int)voices.size(), -1);
					}
					ImGui::Dummy(ImVec2(0, 6));
					ImGui::BeginGroup();
					Ui::FieldLabel("RATE");
					ImGui::SetNextItemWidth(100);
					ImGui::InputInt("##tts_rate", &m_tts_rate, 0, 0);
					if (m_tts_rate < -10) m_tts_rate = -10;
					if (m_tts_rate > 10) m_tts_rate = 10;
					ImGui::EndGroup();
					ImGui::SameLine(0, 10);
					ImGui::BeginGroup();
					Ui::FieldLabel("GUILD ID");
					ImGui::SetNextItemWidth(200);
					Ui::InputText("tts_guild", m_tts_guild, sizeof(m_tts_guild), "Own guild for upload", 200, true);
					ImGui::EndGroup();
					ImGui::Dummy(ImVec2(0, 6));
					ImGui::BeginGroup();
					Ui::FieldLabel("SOUND NAME");
					Ui::InputText("tts_name", m_tts_name, sizeof(m_tts_name), "Upload name", 200);
					ImGui::EndGroup();
					ImGui::SameLine(0, 10);
					ImGui::BeginGroup();
					Ui::FieldLabel("CHANNEL ID");
					Ui::InputText("tts_channel", m_tts_channel, sizeof(m_tts_channel), "Where to play", 200, true);
					ImGui::EndGroup();
					ImGui::Dummy(ImVec2(0, 4));
					Ui::Check("Play after upload", &m_tts_play);
					Ui::HelpText("Max 5.2 seconds and 512 KiB after the upload. Ogg is native to soundboard.");
				}
				ImGui::Dummy(ImVec2(0, 4));
				Ui::Divider();
				{
					float half = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
					if (m_tts_busy)
					{
						Ui::Pill("Working...", Ui::PillAmber);
					}
					else if (Ui::Button("Speak", half, Ui::ButtonPrimary, 28))
					{
						std::string text = Trimmed(m_tts_text);
						std::string guild = Trimmed(m_tts_guild);
						std::string name = Trimmed(m_tts_name);
						std::string chan = Trimmed(m_tts_channel);
						int voice = m_tts_voice, rate = m_tts_rate;
						bool play = m_tts_play;
						if (text.empty()) m_tts_error = "Empty text";
						else if (guild.empty()) m_tts_error = "Need own guild id (for upload)";
						else
						{
							m_tts_busy = true; m_tts_error.clear();
							std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
							std::thread([this, client, text, guild, name, chan, voice, rate, play]() {
								char temp[MAX_PATH] = {};
								GetTempPathA(MAX_PATH, temp);
								std::string wav = std::string(temp) + "AvirA_sb.wav";
								std::string err;
								Sapi::WavInfo info;
								if (!Sapi::ToWav(text, wav, voice, rate, err) || !Sapi::ReadWav(wav, info, err))
								{
									m_tts_error = "TTS: " + err;
									std::remove(wav.c_str());
									m_tts_busy = false;
									return;
								}
								if (Sapi::Duration(info) > 5.2) m_tts_error = "Warning: clip is longer than the soundboard limit";
								std::string bytes;
								FILE* f = nullptr;
								if (fopen_s(&f, wav.c_str(), "rb") == 0 && f)
								{
									std::fseek(f, 0, SEEK_END);
									long sz = std::ftell(f);
									std::fseek(f, 0, SEEK_SET);
									bytes.resize((size_t)sz);
									size_t got = std::fread(&bytes[0], 1, bytes.size(), f);
									bytes.resize(got);
									std::fclose(f);
								}
								std::string sid, up_err;
								if (client->UploadSoundboard(guild, name.empty() ? "tts" + FormatU64(NowSeconds() % 1000) : name, "data:audio/wav;base64," + Base64Encode(bytes), sid, up_err))
								{
									m_tts_error = "Uploaded " + sid;
									if (play && !chan.empty()) { std::string perr; client->PlaySoundboard(chan, sid, guild, perr); }
								}
								else m_tts_error = "Upload: " + up_err;
								std::remove(wav.c_str());
								m_tts_busy = false;
							}).detach();
						}
					}
					ImGui::SameLine(0, 6);
					if (Ui::Button("Send voice message", half, Ui::ButtonNormal, 28))
					{
						std::string text = Trimmed(m_tts_text);
						std::string chan = Trimmed(m_tts_channel);
						if (text.empty() || chan.empty()) m_tts_error = "Need text and channel id";
						else
						{
							int voice = m_tts_voice, rate = m_tts_rate;
							m_tts_busy = true; m_tts_error.clear();
							std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
							std::thread([this, client, text, chan, voice, rate]() {
								char temp[MAX_PATH] = {};
								GetTempPathA(MAX_PATH, temp);
								std::string wav = std::string(temp) + "AvirA_vm.wav";
								std::string err;
								if (!Sapi::ToWav(text, wav, voice, rate, err)) m_tts_error = "TTS: " + err;
								else { std::string verr; if (client->SendVoiceMessage(chan, wav, verr)) m_tts_error = "Voice message sent"; else m_tts_error = "Send: " + verr; }
								std::remove(wav.c_str());
								m_tts_busy = false;
							}).detach();
						}
					}
					if (!m_tts_error.empty()) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_tts_error.c_str()); }
				}
				Ui::EndCard();
			}
			else
			{
				Ui::BeginCard("##voice_roulette");
				Ui::CardHeader("Channel roulette", "Ring until someone joins the channel");
				{
					Ui::FieldLabel("VOICE CHANNEL ID");
					Ui::InputText("vr_channel", m_vr_channel, sizeof(m_vr_channel), "Channel to call from", -1, true);
					ImGui::Dummy(ImVec2(0, 6));
					Ui::FieldLabel("USER IDS");
					Ui::InputText("vr_users", m_vr_users, sizeof(m_vr_users), "Empty rings everyone", -1, true);
					Ui::HelpText("Call ends when any other user joins the same voice channel, or when stopped.");
				}
				ImGui::Dummy(ImVec2(0, 4));
				Ui::Divider();
				if (m_vr_busy)
				{
					Ui::Pill("Ringing", Ui::PillAmber);
					ImGui::SameLine(0, 8);
					if (Ui::Button("Stop", 90, Ui::ButtonDanger, 28)) m_vr_stop = true;
					ImGui::Dummy(ImVec2(0, 4));
					Ui::Tiny(m_vr_status.c_str());
				}
				else if (Ui::Button("Start roulette", 150, Ui::ButtonDanger, 28))
				{
					std::string chan = Trimmed(m_vr_channel);
					std::vector<std::string> users = SplitIds(m_vr_users);
					if (chan.empty()) m_vr_status = "Need channel id";
					else
					{
						m_vr_busy = true; m_vr_stop = false; m_vr_status = "starting...";
						std::shared_ptr<C_DiscordClient> client = ActionClient(m_voice_account);
						C_Tracker* tracker = m_store.Tracker();
						std::thread([this, client, tracker, chan, users]() {
							C_Gateway* g = tracker->Gateway();
							if (!g->Running()) g->Start();
							if (!g->WaitLive(10000)) { m_vr_status = "Gateway not live"; m_vr_busy = false; return; }
							g->SendVoice("", chan, false, false, false, false);
							std::string vg, vc;
							for (int i = 0; i < 50 && vc.empty(); i++) { std::this_thread::sleep_for(std::chrono::milliseconds(100)); g->SelfVoice(vg, vc); }
							if (vc != chan) { g->SendVoice("", "", false, false, false, false); m_vr_status = "Call join failed"; m_vr_busy = false; return; }
							int rings = 0;
							while (!m_vr_stop.load())
							{
								std::string user, other_chan;
								g->OtherVoice(user, other_chan);
								if (other_chan == chan) { m_vr_status = "Answered by " + user; break; }
								std::string err;
								client->RingCall(chan, users, err);
								rings++;
								m_vr_status = "Rings: " + FormatI32(rings);
								for (int left = 0; left < 30 && !m_vr_stop.load(); left++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
							}
							g->SendVoice("", "", false, false, false, false);
							if (!m_vr_stop.load() && m_vr_status.find("Answered") == std::string::npos) m_vr_status = "Stopped after " + FormatI32(rings) + " rings";
							m_vr_busy = false;
						}).detach();
					}
				}
				if (!m_vr_busy && !m_vr_status.empty()) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_vr_status.c_str()); }
				Ui::EndCard();
			}
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(16, 1));
			ImGui::TableNextColumn();
			Ui::BeginCard("##voice_state_card");
			Ui::CardHeader("Voice session", live_channel.empty() ? "Disconnected" : "Connected");
			Ui::KeyValue("Account", m_voice_account.empty() ? "Main account" : m_voice_account.c_str(), true);
			Ui::KeyValue("Channel", live_channel.empty() ? "-" : live_channel.c_str(), true);
			std::vector<std::string> voice_users;
			if (!live_channel.empty())
				gw->VoiceUsers(live_channel, voice_users);
			Ui::KeyValue("In voice", FormatI32((int)voice_users.size()).c_str(), true);
			Ui::KeyValue("Sitter", m_voip_on ? "On" : "Off", true);
			Ui::KeyValue("State", m_voip_state.empty() ? "idle" : m_voip_state.c_str(), true);
			Ui::Divider();
			if (live_channel.empty()) Ui::Tiny("Connect on the Connection tab first.");
			else if (Ui::Button("Leave voice", 0, Ui::ButtonDanger, 28))
			{
				m_voip_on = false;
				gw->SendVoice("", "", m_voip_mute, m_voip_deaf, m_voip_video, false);
				m_voip_state = "stopped";
			}
			Ui::EndCard();
			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##voice_note");
			Ui::CardHeader("Note", "");
			Ui::Callout("Soundboard playback requires an active voice connection. Joining takes 1-3 seconds after the gateway acknowledges.");
			Ui::EndCard();
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
	void C_App::DrawUiServer()
	{
		auto& entries = m_store.Spammer()->Entries();
		std::vector<const char*> guild_names;
		std::vector<std::string> guild_keep;
		guild_names.push_back("Pick server");
		for (auto& entry : entries) guild_keep.push_back(entry.m_guild.m_name);
		for (auto& name : guild_keep) guild_names.push_back(name.c_str());
		const char* server_tabs[] = { "Dump", "Clone" };
		Ui::TabBar("server_tabs", server_tabs, 2, &m_ui_server_tab);
		ImGui::Dummy(ImVec2(0, 14));
		if (m_ui_server_tab == 0)
		{
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
			if (ImGui::BeginTable("##server_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
				ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::BeginCard("##server_source");
				Ui::CardHeader("Source", "What to read");
				{
					Ui::FieldLabel("SERVER");
					if (m_dump_guild_index >= (int)guild_names.size()) m_dump_guild_index = 0;
					Ui::Combo("dump_guild", &m_dump_guild_index, guild_names.data(), (int)guild_names.size(), 0);
					ImGui::Dummy(ImVec2(0, 8));
					Ui::FieldLabel("INCLUDE");
					Ui::KeyValue("Structure", "Roles, channels, categories", true);
					Ui::KeyValue("Assets", "Emojis, stickers, soundboard", true);
					std::string scope = m_dump_all ? "Full history" : FormatI32(m_dump_pages) + " pages per channel";
					Ui::KeyValue("Messages", scope.c_str(), true);
					ImGui::Dummy(ImVec2(0, 8));
					ImGui::BeginGroup();
					Ui::FieldLabel("PAGES PER CHANNEL");
					ImGui::SetNextItemWidth(140);
					bool pages_edit = ImGui::InputInt("##dump_pages", &m_dump_pages, 0, 0);
					if (m_dump_pages < 1) m_dump_pages = 1;
					if (m_dump_pages > 500) m_dump_pages = 500;
					if (pages_edit) { m_store.SetDumpPages(m_dump_pages); m_store_dirty = true; }
					ImGui::EndGroup();
					ImGui::SameLine(0, 12);
					ImGui::BeginGroup();
					Ui::FieldLabel("MESSAGES PER PAGE");
					ImGui::SetNextItemWidth(140);
					bool msgs_edit = ImGui::InputInt("##dump_msgs", &m_dump_msgs, 0, 0);
					if (m_dump_msgs < 10) m_dump_msgs = 10;
					if (m_dump_msgs > 100) m_dump_msgs = 100;
					if (msgs_edit) { m_store.SetDumpMsgs(m_dump_msgs); m_store_dirty = true; }
					ImGui::EndGroup();
					ImGui::Dummy(ImVec2(0, 6));
					if (Ui::Check("All history", &m_dump_all)) { m_store.SetDumpAll(m_dump_all); m_store_dirty = true; }
				}
				ImGui::Dummy(ImVec2(0, 4));
				Ui::Divider();
				{
					float bw = 150.0f;
					if (m_dump_busy)
					{
						ImGui::BeginDisabled(); Ui::Button("Dumping...", bw, Ui::ButtonPrimary, 28); ImGui::EndDisabled();
						ImGui::SameLine(0, 6);
						if (Ui::Button("Stop", bw, Ui::ButtonDanger, 28)) m_dump_cancel = true;
						ImGui::Dummy(ImVec2(0, 4));
						Ui::Tiny(m_dump_status.c_str());
					}
					else if (Ui::Button("Start dump", bw, Ui::ButtonPrimary, 28))
					{
						if (m_dump_guild_index <= 0 || (size_t)(m_dump_guild_index - 1) >= entries.size()) m_dump_status = "Pick a server first";
						else
						{
							std::string guild = entries[m_dump_guild_index - 1].m_guild.m_id;
							int pages = m_dump_pages;
							int per_page = m_dump_msgs;
							bool all = m_dump_all;
							m_dump_cancel = false;
							m_dump_busy = true;
							m_dump_path.clear();
							std::shared_ptr<C_DiscordClient> client = ActionClient(m_server_account);
							std::thread([this, client, guild, pages, per_page, all]() {
								char docs[MAX_PATH] = {};
								std::string dir = ".";
								if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_MYDOCUMENTS, nullptr, 0, docs))) dir = docs;
								std::string path = dir + "\\AvirA_dump_" + guild + ".txt";
								std::string out = "\xEF\xBB\xBF";
								out += "AvirA server dump " + guild + "\nExported " + TimeString(NowSeconds()) + "\n\n";
								m_dump_status = "roles...";
								std::vector<S_Role> roles;
								client->FetchRoles(guild, roles);
								out += "--- ROLES (" + FormatU64(roles.size()) + ") ---\n";
								for (auto& role : roles) out += role.m_id + " " + role.m_name + " color:" + FormatI32(role.m_color) + (role.m_managed ? " managed" : "") + "\n";
								m_dump_status = "channels...";
								std::vector<S_Channel> channels;
								client->FetchChannels(guild, channels);
								out += "\n--- CHANNELS (" + FormatU64(channels.size()) + ") ---\n";
								for (auto& channel : channels) out += channel.m_id + " [" + C_DiscordClient::KindLabel(channel.m_kind) + "] " + channel.m_name + "\n";
								m_dump_status = "emojis...";
								std::vector<S_GuildEmoji> emojis;
								client->FetchGuildEmojis(guild, emojis);
								out += "\n--- EMOJIS (" + FormatU64(emojis.size()) + ") ---\n";
								for (auto& emoji : emojis) out += emoji.m_name + ":" + emoji.m_id + (emoji.m_animated ? " animated" : "") + "\n";
								std::vector<S_Sticker> stickers;
								client->FetchStickers(guild, stickers);
								out += "\n--- STICKERS (" + FormatU64(stickers.size()) + ") ---\n";
								for (auto& sticker : stickers) out += sticker.m_id + " " + sticker.m_name + "\n";
								std::vector<S_Sound> sounds;
								client->FetchSounds(guild, sounds);
								out += "\n--- SOUNDBOARD (" + FormatU64(sounds.size()) + ") ---\n";
								for (auto& sound : sounds) out += sound.m_id + " " + sound.m_name + "\n";
								m_dump_status = "members...";
								out += "\n--- MEMBERS ---\n";
								std::string after;
								for (int page = 0; page < (all ? 500 : 50); page++)
								{
									std::vector<S_GuildMember> members;
									if (!client->FetchMembersPage(guild, after, members) || members.empty()) break;
									for (auto& member : members) out += member.m_id + " " + (member.m_nick.empty() ? "-" : member.m_nick) + (member.m_bot ? " [bot]" : "") + "\n";
									after = members.back().m_id;
									if (members.size() < 100) break;
									std::this_thread::sleep_for(std::chrono::milliseconds(300));
								}
								for (size_t c = 0; c < channels.size(); c++)
								{
									if (channels[c].m_kind != 0 && channels[c].m_kind != 5) continue;
									m_dump_status = "messages #" + channels[c].m_name;
									out += "\n--- MESSAGES #" + channels[c].m_name + " (" + channels[c].m_id + ") ---\n";
									std::string before;
									int max_pages = all ? 1000000 : pages;
									for (int page = 0; page < max_pages; page++)
									{
										if (m_dump_cancel.load()) break;
										std::vector<C_Json> msgs;
										if (!client->FetchMessages(channels[c].m_id, per_page, before, msgs) || msgs.empty()) break;
										for (int i = (int)msgs.size() - 1; i >= 0; i--)
										{
											auto& msg = msgs[i];
											const C_Json* author = msg.Find("author");
											std::string name = author ? author->GetText("username") : "user";
											out += "[" + TimeString(C_DiscordClient::SnowflakeTime(msg.GetText("id"))) + "] " + name + ": " + msg.GetText("content") + "\n";
											const C_Json* atts = msg.Find("attachments");
											if (atts && atts->m_type == E_JsonType::List) for (size_t k = 0; k < atts->Size(); k++) out += "    [file] " + atts->At(k).GetText("url") + "\n";
										}
										before = msgs[0].GetText("id");
										if (msgs.size() < (size_t)per_page) break;
										for (int left = 0; left < 3 && !m_dump_cancel.load(); left++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
									}
								}
								FILE* file = nullptr;
								if (fopen_s(&file, path.c_str(), "wb") == 0 && file)
								{
									std::fwrite(out.data(), 1, out.size(), file);
									std::fclose(file);
									m_dump_path = path;
									m_dump_status = "Saved " + FormatU64(roles.size()) + " roles, " + FormatU64(channels.size()) + " channels";
								}
								else m_dump_status = "Save failed";
								m_dump_busy = false;
							}).detach();
						}
					}
					else
					{
						if (Ui::Button("Open folder", bw, Ui::ButtonNormal, 28)) ShellExecuteA(nullptr, "open", "%USERPROFILE%\\Documents", nullptr, nullptr, SW_SHOWNORMAL);
						if (!m_dump_path.empty()) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_dump_path.c_str()); }
					}
				}
				Ui::EndCard();
				ImGui::TableNextColumn();
				ImGui::Dummy(ImVec2(16, 1));
				ImGui::TableNextColumn();
				Ui::BeginCard("##server_summary");
				Ui::CardHeader("Summary", "");
				Ui::KeyValue("Server", m_dump_guild_index > 0 && (size_t)(m_dump_guild_index - 1) < entries.size() ? entries[m_dump_guild_index - 1].m_guild.m_name.c_str() : "-");
				Ui::KeyValue("Scope", (m_dump_all ? "Full history" : FormatI32(m_dump_pages) + " pages").c_str(), true);
				Ui::KeyValue("Per page", (FormatI32(m_dump_msgs) + " messages").c_str(), true);
				Ui::KeyValue("Output", "Documents", true);
				Ui::Divider();
				if (m_dump_busy) { ImGui::BeginDisabled(); Ui::Button("Dumping...", 0, Ui::ButtonPrimary, 28); ImGui::EndDisabled(); }
				else Ui::Tiny("Start the dump from the Source card.");
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##server_perm");
				Ui::CardHeader("Permissions", "");
				Ui::Callout("Needs View Channels and Read Message History where messages are included. Missing permissions skip the object instead of failing.");
				Ui::EndCard();
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
		}
		else
		{
			Ui::Banner("Clone writes to the target.", "Existing channels and roles with the same names are reused or skipped; nothing is deleted.");
			ImGui::Dummy(ImVec2(0, 8));
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
			if (ImGui::BeginTable("##clone_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
				ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 292.0f);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				Ui::BeginCard("##clone_card");
				Ui::CardHeader("Clone", "Copy structure into another guild");
				{
					Ui::FieldLabel("SOURCE");
					if (m_clone_source_index >= (int)guild_names.size()) m_clone_source_index = 0;
					Ui::Combo("clone_source", &m_clone_source_index, guild_names.data(), (int)guild_names.size(), 0);
					ImGui::Dummy(ImVec2(0, 8));
					Ui::FieldLabel("TARGET GUILD ID");
					Ui::InputText("clone_target", m_clone_target, sizeof(m_clone_target), "Target guild id (your own server)", -1, true);
					ImGui::Dummy(ImVec2(0, 6));
					Ui::FieldLabel("COPY");
					Ui::Check("Roles", &m_clone_roles);
					Ui::Check("Channels", &m_clone_channels);
					Ui::Check("Emojis", &m_clone_emojis);
				}
				ImGui::Dummy(ImVec2(0, 4));
				Ui::Divider();
				if (m_clone_busy) { ImGui::BeginDisabled(); Ui::Button("Cloning...", 0, Ui::ButtonPrimary, 28); ImGui::EndDisabled(); }
				else if (Ui::Button("Start clone", 150, Ui::ButtonPrimary, 28))
				{
					if (m_clone_source_index <= 0 || (size_t)(m_clone_source_index - 1) >= entries.size() || Trimmed(m_clone_target).empty()) m_clone_status = "Pick source server and enter target guild id";
					else
					{
						std::string source = entries[m_clone_source_index - 1].m_guild.m_id;
						std::string target = Trimmed(m_clone_target);
						bool do_roles = m_clone_roles, do_channels = m_clone_channels, do_emojis = m_clone_emojis;
						m_clone_busy = true; m_clone_status.clear();
						std::shared_ptr<C_DiscordClient> client = ActionClient(m_server_account);
						std::thread([this, client, source, target, do_roles, do_channels, do_emojis]() {
							int made_roles = 0, made_channels = 0, made_emojis = 0;
							std::unordered_map<std::string, std::string> parent_map;
							if (do_roles)
							{
								std::vector<S_Role> roles; client->FetchRoles(source, roles);
								for (auto& role : roles) { if (role.m_managed || role.m_name == "@everyone") continue; std::string id, err; if (client->CreateRole(target, role.m_name, role.m_color, id, err)) made_roles++; std::this_thread::sleep_for(std::chrono::milliseconds(250)); }
								m_clone_status = "Roles " + FormatI32(made_roles);
							}
							if (do_channels)
							{
								std::vector<S_Channel> channels; client->FetchChannels(source, channels);
								for (auto& channel : channels) if (channel.m_kind == 4) { std::string id, err; if (client->CreateGuildChannel(target, channel.m_name, 4, "", id, err)) parent_map[channel.m_id] = id; std::this_thread::sleep_for(std::chrono::milliseconds(250)); }
								for (auto& channel : channels) if (channel.m_kind == 0 || channel.m_kind == 2) { std::string id, err; if (client->CreateGuildChannel(target, channel.m_name, channel.m_kind, "", id, err)) made_channels++; std::this_thread::sleep_for(std::chrono::milliseconds(250)); }
							}
							if (do_emojis)
							{
								std::vector<S_GuildEmoji> emojis; client->FetchGuildEmojis(source, emojis);
								for (size_t i = 0; i < emojis.size() && i < 20; i++) { std::string url = "https://cdn.discordapp.com/emojis/" + emojis[i].m_id + (emojis[i].m_animated ? ".gif" : ".png") + "?size=128"; std::string bytes, mime; if (client->Http()->GetFull(url, bytes, mime) && !bytes.empty()) { std::string id, err; if (client->CreateEmoji(target, emojis[i].m_name, "data:" + (mime.empty() ? "image/png" : mime) + ";base64," + Base64Encode(bytes), id, err)) made_emojis++; } std::this_thread::sleep_for(std::chrono::milliseconds(400)); }
							}
							m_clone_status = "Roles " + FormatI32(made_roles) + ", channels " + FormatI32(made_channels) + ", emojis " + FormatI32(made_emojis);
							m_clone_busy = false;
						}).detach();
					}
				}
				if (!m_clone_status.empty()) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_clone_status.c_str()); }
				Ui::EndCard();
				ImGui::TableNextColumn();
				ImGui::Dummy(ImVec2(16, 1));
				ImGui::TableNextColumn();
				Ui::BeginCard("##clone_warn");
				Ui::CardHeader("Before you start", "");
				Ui::Callout("Cloning roles and channels can hit guild creation limits. Stop immediately on 429.", true);
				Ui::EndCard();
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
		}
	}
	void C_App::DrawUiSettings()
	{
		const char* settings_tabs[] = { "Account", "LLM usage", "Status rotator", "Config", "About" };
		const int kTabCount = 5;
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##settings_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("nav", ImGuiTableColumnFlags_WidthFixed, 164.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 18.0f);
			ImGui::TableSetupColumn("content", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			for (int i = 0; i < kTabCount; i++)
			{
				if (Ui::Button(settings_tabs[i], 164, m_ui_settings_tab == i ? Ui::ButtonSubtle : Ui::ButtonQuiet, 30)) m_ui_settings_tab = i;
			}
			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(18, 1));
			ImGui::TableNextColumn();
			if (m_ui_settings_tab == 0)
			{
				auto accounts = m_store.Accounts();
				Ui::BeginCard("##set_active");
				Ui::CardHeader("Active account", "Used for sending and gateway events");
				{
					ImGui::BeginGroup();
					Ui::FieldLabel("NAME");
					ImGui::TextUnformatted(m_store.MeName().empty() ? "-" : m_store.MeName().c_str());
					ImGui::EndGroup();
					ImGui::SameLine(0, 20);
					ImGui::BeginGroup();
					Ui::FieldLabel("USER ID");
					Ui::Mono(m_store.MeId().empty() ? "-" : m_store.MeId().c_str());
					ImGui::EndGroup();
					ImGui::SameLine(0, 20);
					ImGui::BeginGroup();
					Ui::FieldLabel("STATE");
					Ui::Pill(m_store.Logged() ? "Connected" : "Offline", m_store.Logged() ? Ui::PillGreen : Ui::PillNeutral);
					ImGui::EndGroup();
					ImGui::Dummy(ImVec2(0, 8));
					Ui::FieldLabel("TOKEN");
					{
						std::string token = m_store.Token();
						float w = ImGui::GetContentRegionAvail().x - 84.0f;
						ImGui::PushID("active_token");
						if (m_ui_key_visible)
						{
							char buffer[512] = {};
							snprintf(buffer, sizeof(buffer), "%s", token.c_str());
							Ui::InputText("token_show", buffer, sizeof(buffer), "", w, true, true);
						}
						else
						{
							char masked[512] = {};
							for (size_t i = 0; i < token.size() && i < sizeof(masked) - 1; i++) masked[i] = '*';
							Ui::InputText("token_hide", masked, sizeof(masked), "", w, true, true);
						}
						ImGui::SameLine(0, 4);
						if (Ui::IconButton("show", Ui::IconEye, 28, 14, m_ui_key_visible ? "Hide token" : "Reveal token")) m_ui_key_visible = !m_ui_key_visible;
						ImGui::SameLine(0, 4);
						if (Ui::IconButton("copy", Ui::IconCopy, 28, 14, "Copy token")) ImGui::SetClipboardText(token.c_str());
						ImGui::PopID();
					}
					Ui::HelpText("Stored locally in plain text. The config file is not encrypted.");
				}
				Ui::Divider();
				{
					if (m_ui_test_busy)
					{
						Ui::Pill("Testing...", Ui::PillAmber);
					}
					else if (Ui::Button("Test token", 130, Ui::ButtonNormal, 28))
					{
						std::string token = m_store.Token();
						if (token.empty()) m_ui_test_status = "No token";
						else
						{
							m_ui_test_busy = true;
							m_ui_test_status.clear();
							std::thread([this, token]() {
								C_DiscordClient check;
								check.SetToken(token);
								std::string name, id;
								m_ui_test_status = check.CheckToken(name, id) ? "Valid: " + name : "Invalid token";
								m_ui_test_busy = false;
							}).detach();
						}
					}
					if (!m_ui_test_status.empty()) { ImGui::SameLine(0, 8); Ui::Tiny(m_ui_test_status.c_str()); }
				}
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##set_accounts");
				Ui::CardHeader("Saved accounts", (FormatU64(accounts.size()) + (accounts.size() == 1 ? " account" : " accounts")).c_str());
				{
					if (accounts.empty()) Ui::Tiny("No saved accounts. Add a token below or log in again.");
					else
					{
						Ui::PushTableStyle();
						if (ImGui::BeginTable("##set_accounts_tbl", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
						{
							ImGui::TableSetupColumn("account", ImGuiTableColumnFlags_WidthStretch, 1.0f);
							ImGui::TableSetupColumn("state", ImGuiTableColumnFlags_WidthFixed, 92.0f);
							ImGui::TableSetupColumn("action", ImGuiTableColumnFlags_WidthFixed, 84.0f);
							for (size_t i = 0; i < accounts.size(); i++)
							{
								bool active = accounts[i].m_id == m_store.MeId();
								ImGui::TableNextRow();
								ImGui::TableNextColumn();
								ImGui::TextUnformatted(accounts[i].m_name.c_str());
								if (g_font_small) ImGui::PushFont(g_font_small);
								ImGui::TextDisabled("%s", accounts[i].m_id.c_str());
								if (g_font_small) ImGui::PopFont();
								ImGui::TableNextColumn();
								Ui::Pill(active ? "Active" : "Saved", active ? Ui::PillGreen : Ui::PillNeutral);
								ImGui::TableNextColumn();
								ImGui::PushID((int)i);
								if (Ui::Button("Forget", 74, Ui::ButtonSubtle, 24))
								{
									m_store.RemoveAccount(accounts[i].m_id);
									m_store.Save();
									if (active) Logout();
									ImGui::PopID();
									break;
								}
								ImGui::PopID();
							}
							ImGui::EndTable();
						}
						Ui::PopTableStyle();
					}
					ImGui::Dummy(ImVec2(0, 8));
					Ui::Divider();
					Ui::FieldLabel("ADD TOKEN");
					Ui::InputText("settings_token", m_settings_token, sizeof(m_settings_token), "Paste a token to validate and save", -1, true);
					ImGui::Dummy(ImVec2(0, 6));
					if (Ui::Button("Add account", 130, Ui::ButtonPrimary, 28))
					{
						m_settings_token_error.clear();
						std::string token = Trimmed(m_settings_token);
						if (token.empty()) m_settings_token_error = "Empty token";
						else
						{
							C_DiscordClient check;
							check.SetToken(token);
							std::string name, id;
							if (!check.CheckToken(name, id)) m_settings_token_error = "Bad token";
							else
							{
								m_store.AddOrUpdateAccount(id, name, token);
								m_store.Save();
								memset(m_settings_token, 0, sizeof(m_settings_token));
							}
						}
					}
					if (!m_settings_token_error.empty()) { ImGui::SameLine(0, 8); Ui::Tiny(m_settings_token_error.c_str()); }
				}
				Ui::EndCard();
			}
			else if (m_ui_settings_tab == 1)
			{
				C_Llm& llm = m_store.Responder()->Llm();
				C_Llm::S_Usage usage = llm.Usage();
				auto providers = llm.Providers();
				ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
				if (ImGui::BeginTable("##usage_stats", 4, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
				{
					ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthStretch, 1.0f);
					ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthStretch, 1.0f);
					ImGui::TableSetupColumn("c", ImGuiTableColumnFlags_WidthStretch, 1.0f);
					ImGui::TableSetupColumn("d", ImGuiTableColumnFlags_WidthStretch, 1.0f);
					ImGui::TableNextRow();
					const ImU32 colors[] = { Ui::Accent, Ui::Blue, Ui::Green, Ui::Red };
					const char* labels[] = { "REQUESTS", "SUCCEEDED", "FAILED", "CHARS OUT" };
					std::string values[] = { FormatU64(usage.m_req), FormatU64(usage.m_ok), FormatU64(usage.m_err), FormatU64(usage.m_chars) };
					std::string subs[] = { "this session", "today " + FormatU64(usage.m_day_ok), "today " + FormatU64(usage.m_day_err), "text returned" };
					for (int i = 0; i < 4; i++)
					{
						ImGui::TableNextColumn();
						if (i) ImGui::Dummy(ImVec2(8, 1));
						Ui::BeginCard((std::string("##usage_stat_") + FormatI32(i)).c_str(), 92);
						DrawStat(ImGui::GetCursorScreenPos(), ImGui::GetContentRegionAvail().x, labels[i], values[i], subs[i], colors[i]);
						Ui::EndCard();
					}
					ImGui::EndTable();
				}
				ImGui::PopStyleVar();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##usage_providers");
				Ui::CardHeader("Providers", "Current configuration");
				{
					Ui::PushTableStyle();
					if (ImGui::BeginTable("##usage_tbl", 4, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
					{
						ImGui::TableSetupColumn("provider", ImGuiTableColumnFlags_WidthStretch, 1.0f);
						ImGui::TableSetupColumn("base", ImGuiTableColumnFlags_WidthStretch, 1.2f);
						ImGui::TableSetupColumn("models", ImGuiTableColumnFlags_WidthFixed, 90.0f);
						ImGui::TableSetupColumn("state", ImGuiTableColumnFlags_WidthFixed, 90.0f);
						int shown = 0;
						for (size_t i = 0; i < providers.size(); i++)
						{
							if (providers[i].m_base.empty() && providers[i].m_key.empty() && providers[i].m_models.empty()) continue;
							int enabled = 0;
							for (auto& model : providers[i].m_models) if (model.m_on) enabled++;
							bool active = (int)i == llm.ActiveProvider();
							shown++;
							ImGui::TableNextRow();
							ImGui::TableNextColumn();
							std::string provider_name = Trimmed(providers[i].m_name);
							if (provider_name.empty() || (providers[i].m_base.empty() && providers[i].m_models.empty())) provider_name = "Unnamed provider";
							ImGui::TextUnformatted(provider_name.c_str());
							ImGui::TableNextColumn();
							Ui::Mono(providers[i].m_base.empty() ? "-" : providers[i].m_base.c_str());
							ImGui::TableNextColumn();
							Ui::Mono((FormatI32(enabled) + " / " + FormatI32((int)providers[i].m_models.size())).c_str());
							ImGui::TableNextColumn();
							Ui::Pill(active ? "Active" : "Idle", active ? Ui::PillGreen : Ui::PillNeutral);
						}
						if (!shown)
						{
							ImGui::TableNextRow();
							ImGui::TableNextColumn();
							Ui::Tiny("No providers configured. Add one on the Auto-responder page.");
						}
						ImGui::EndTable();
					}
					Ui::PopTableStyle();
				}
				Ui::Divider();
				if (Ui::Button("Reset counters", 140, Ui::ButtonNormal, 28)) llm.UsageReset();
				Ui::EndCard();
			}
			else if (m_ui_settings_tab == 2)
			{
				Ui::BeginCard("##rot_status");
				Ui::CardHeader("Status rotator", "One custom status per line");
				{
					MultilineBox("rot_status", m_rot_status, sizeof(m_rot_status), 62);
					ImGui::Dummy(ImVec2(0, 6));
					ImGui::BeginGroup();
					Ui::FieldLabel("ROTATE EVERY");
					ImGui::SetNextItemWidth(120);
					ImGui::InputInt("##rot_status_int", &m_rot_status_int, 0, 0);
					if (m_rot_status_int < 5) m_rot_status_int = 5;
					if (m_rot_status_int > 3600) m_rot_status_int = 3600;
					ImGui::EndGroup();
					ImGui::SameLine(0, 12);
					bool status_on = m_rot_status_on;
					if (Ui::Check("Rotate status", &status_on))
					{
						m_rot_status_on = status_on;
						if (status_on) StartStatusRotator();
						C_Store::S_RotCfg cfg = m_store.RotCfg();
						cfg.m_status = m_rot_status;
						cfg.m_status_int = m_rot_status_int;
						cfg.m_status_on = status_on;
						m_store.SetRotCfg(cfg);
						m_store_dirty = true;
					}
				}
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##rot_act");
				Ui::CardHeader("Activity rotator", "One activity per line");
				{
					MultilineBox("rot_act", m_rot_act, sizeof(m_rot_act), 52);
					ImGui::Dummy(ImVec2(0, 6));
					ImGui::BeginGroup();
					Ui::FieldLabel("ROTATE EVERY");
					ImGui::SetNextItemWidth(120);
					ImGui::InputInt("##rot_act_int", &m_rot_act_int, 0, 0);
					if (m_rot_act_int < 5) m_rot_act_int = 5;
					if (m_rot_act_int > 3600) m_rot_act_int = 3600;
					ImGui::EndGroup();
					ImGui::SameLine(0, 12);
					ImGui::BeginGroup();
					Ui::FieldLabel("TYPE");
					const char* types[] = { "Playing", "Listening", "Watching", "Streaming" };
					Ui::Combo("rot_type", &m_rot_act_type, types, 4, 140);
					ImGui::EndGroup();
					ImGui::SameLine(0, 12);
					bool act_on = m_rot_act_on;
					if (Ui::Check("Rotate activity", &act_on))
					{
						m_rot_act_on = act_on;
						if (act_on) StartActivityRotator();
						C_Store::S_RotCfg cfg = m_store.RotCfg();
						cfg.m_act = m_rot_act;
						cfg.m_act_type = m_rot_act_type;
						cfg.m_act_int = m_rot_act_int;
						cfg.m_act_on = act_on;
						m_store.SetRotCfg(cfg);
						m_store_dirty = true;
					}
				}
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##rot_profile");
				Ui::CardHeader("Profile", "Applied to the active account");
				{
					float half = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
					ImGui::BeginGroup();
					Ui::FieldLabel("BIO");
					Ui::InputText("rot_bio", m_rot_bio, sizeof(m_rot_bio), "About me", half);
					ImGui::EndGroup();
					ImGui::SameLine(0, 8);
					ImGui::BeginGroup();
					Ui::FieldLabel("PRONOUNS");
					Ui::InputText("rot_pron", m_rot_pron, sizeof(m_rot_pron), "Pronouns", half);
					ImGui::EndGroup();
				}
				Ui::Divider();
				if (Ui::Button("Apply profile", 140, Ui::ButtonPrimary, 28) && m_store.Logged())
				{
					m_rot_error.clear();
					C_DiscordClient* client = m_store.Client();
					std::string bio = m_rot_bio, pron = m_rot_pron;
					std::thread([this, client, bio, pron]() { std::string err; m_rot_error = client->PatchProfile(bio, pron, err) ? "Profile updated" : err; }).detach();
				}
				if (!m_rot_error.empty()) { ImGui::Dummy(ImVec2(0, 4)); Ui::Tiny(m_rot_error.c_str()); }
				Ui::EndCard();
			}
			else if (m_ui_settings_tab == 3)
			{
				Ui::BeginCard("##set_storage");
				Ui::CardHeader("Storage", "Where state is written");
				{
					Ui::FieldLabel("CONFIG FILE");
					std::string path = m_store.ConfigPath();
					float w = ImGui::GetContentRegionAvail().x - 36.0f;
					Ui::Mono(path.c_str());
					ImGui::SameLine(w);
					if (Ui::IconButton("cfg_copy", Ui::IconCopy, 28, 14, "Copy path")) ImGui::SetClipboardText(path.c_str());
					Ui::HelpText("The path is resolved at launch. Editing the file while the tool runs can lose changes.");
				}
				Ui::Divider();
				float bw = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
				if (Ui::Button("Open folder", bw, Ui::ButtonNormal, 28))
				{
					std::string folder = m_store.ConfigPath();
					size_t cut = folder.find_last_of("\\/");
					if (cut != std::string::npos) folder = folder.substr(0, cut);
					ShellExecuteA(nullptr, "open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
				}
				ImGui::SameLine(0, 8);
				if (Ui::Button("Reload config", bw, Ui::ButtonNormal, 28)) m_cfg_status = "Restart the app to reload the config";
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##set_backup");
				Ui::CardHeader("Backup and restore", "");
				{
					std::string path = m_store.ConfigPath();
					float half = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
					if (Ui::Button("Export config", half, Ui::ButtonNormal, 28) && !m_cfg_busy)
					{
						char dest[MAX_PATH] = {};
						OPENFILENAMEA d = {};
						d.lStructSize = sizeof(d);
						d.lpstrFile = dest;
						d.nMaxFile = MAX_PATH;
						d.lpstrFilter = "Cfg\0*.cfg\0All\0*.*\0";
						d.nFilterIndex = 1;
						d.Flags = OFN_OVERWRITEPROMPT;
						if (GetSaveFileNameA(&d))
						{
							m_cfg_busy = true;
							std::string from = path, to = dest;
							std::thread([this, from, to]() { CopyFileA(from.c_str(), to.c_str(), FALSE); m_cfg_status = "Exported to " + to; m_cfg_busy = false; }).detach();
						}
					}
					ImGui::SameLine(0, 8);
					if (Ui::Button("Import config", half, Ui::ButtonNormal, 28) && !m_cfg_busy)
					{
						char src[MAX_PATH] = {};
						OPENFILENAMEA d = {};
						d.lStructSize = sizeof(d);
						d.lpstrFile = src;
						d.nMaxFile = MAX_PATH;
						d.lpstrFilter = "Cfg\0*.cfg\0All\0*.*\0";
						d.nFilterIndex = 1;
						d.Flags = OFN_FILEMUSTEXIST;
						if (GetOpenFileNameA(&d))
						{
							m_cfg_busy = true;
							std::string from = src, to = path;
							std::thread([this, from, to]() { CopyFileA(from.c_str(), to.c_str(), FALSE); m_cfg_status = "Imported - restart the app to apply"; m_cfg_busy = false; }).detach();
						}
					}
					Ui::HelpText("Export includes tokens and API keys in plain text. Store it accordingly.");
					if (!m_cfg_status.empty()) Ui::Tiny(m_cfg_status.c_str());
				}
				Ui::EndCard();

			}
			else
			{
				Ui::BeginCard("##set_about");
				Ui::CardHeader("AvirA Discord Tool", "Desktop automation client");
				{
					Ui::KeyValue("Version", "2.4.1");
					Ui::KeyValue("Build", "x64 / Release");
					Ui::KeyValue("Renderer", "DirectX 11");
					Ui::KeyValue("Interface", "C++17 / ImGui");
					Ui::KeyValue("Config", "%APPDATA%\\AvirA_Discord_Tool.cfg", true);
				}
				Ui::EndCard();
				ImGui::Dummy(ImVec2(0, 12));
				Ui::BeginCard("##set_about_more");
				Ui::CardHeader("This interface", "");
				Ui::Callout("A dense desktop layout: fixed sidebar, task tabs, tables and a context rail.");
				Ui::Divider();
				Ui::KeyValue("ImGui", "Omar Cornut");
				Ui::KeyValue("HTTP / TLS", "WinHTTP");
				Ui::KeyValue("Discord API", "discord.com/developers");
				Ui::EndCard();
			}
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
	}
}
