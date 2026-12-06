#include "App.hpp"
#include "Ui.hpp"
#include "Theme.hpp"
#include <Windows.h>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace AvirA
{
	void C_App::DrawUiS2t()
	{
		if (!m_s2t_devices_loaded)
		{
			m_s2t_devices = m_s2t.Devices();
			m_s2t_devices.insert(m_s2t_devices.begin(), std::make_pair(std::string(), std::string("Default microphone")));
			m_s2t_devices_loaded = true;
		}
		S_S2tConfig cfg = m_s2t_cfg;
		S_S2tStatus st = m_s2t.Status();
		bool dirty = false;
		bool running = m_s2t.Running();
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
		if (ImGui::BeginTable("##s2t_grid", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("main", ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("gap", ImGuiTableColumnFlags_WidthFixed, 16.0f);
			ImGui::TableSetupColumn("rail", ImGuiTableColumnFlags_WidthFixed, 320.0f);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();

			Ui::BeginCard("##s2t_live");
			Ui::CardHeader("Live dictation", running ? "Microphone is open" : "Microphone is closed");
			{
				ImVec2 dot_pos = ImGui::GetCursorScreenPos();
				Ui::Dot(ImVec2(dot_pos.x + 4, dot_pos.y + 7), st.m_recording ? Ui::Red : (st.m_error.empty() && running ? Ui::Green : Ui::Text3), 4.0f);
				ImGui::Dummy(ImVec2(12, 0));
				ImGui::SameLine(0, 0);
				Ui::Pill(st.m_state.empty() ? "Stopped" : st.m_state.c_str(), st.m_recording ? Ui::PillRed : (!st.m_error.empty() ? Ui::PillRed : (running ? Ui::PillGreen : Ui::PillNeutral)));
				ImGui::SameLine(0, 10);
				if (cfg.m_bind && cfg.m_mode == 1)
					Ui::Tiny(st.m_hotkey.empty() ? "Hold-to-talk is not bound" : ("Hold " + st.m_hotkey).c_str());
				else Ui::Tiny("Always listening");
				if (st.m_busy)
				{
					ImGui::SameLine(0, 12);
					if (g_font_small) ImGui::TextDisabled("working...");
				}
				ImGui::Dummy(ImVec2(0, 5));
				Ui::Progress(st.m_level, ImVec2(-1, 6));
				bool channel_known = !st.m_channel_name.empty() && st.m_channel_name != "not detected";
				std::string where = (st.m_guild_name.empty() ? std::string("Server not detected") : st.m_guild_name) + "  /  " + (channel_known ? ("#" + st.m_channel_name) : std::string("Select a text channel in Discord"));
				Ui::HelpText(where.c_str());
				if (!st.m_error.empty()) Ui::Callout(st.m_error.c_str(), true);
			}
			Ui::Divider();
			Ui::FieldLabel("Last recognized");
			if (st.m_last_text.empty()) Ui::Muted(cfg.m_bind && cfg.m_mode == 1 ? "Nothing yet. Hold the talk key and speak." : "Nothing yet. Speak and the text will appear in Discord.");
			else ImGui::TextWrapped("%s", st.m_last_text.c_str());
			if (!st.m_last_action.empty())
			{
				ImGui::Dummy(ImVec2(0, 4));
				Ui::Tiny(st.m_last_action.c_str());
			}
			Ui::EndCard();

			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##s2t_draft");
			Ui::CardHeader("Discord message box", "Dictated text, mirrored from the open channel input");
			{
				char draft[2001] = {};
				strncpy_s(draft, st.m_draft.c_str(), sizeof(draft) - 1);
				ImGui::InputTextMultiline("##s2t_draft_text", draft, sizeof(draft), ImVec2(-1, 78), ImGuiInputTextFlags_ReadOnly);
				if (st.m_draft.empty())
				{
					ImVec2 p = ImGui::GetItemRectMin();
					ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + 10, p.y + 8), Ui::Text3, "Empty - dictate and the text will appear here and in Discord");
				}
				float available = ImGui::GetContentRegionAvail().x;
				if (available >= 520.0f)
				{
					float quarter = (available - 24.0f) / 4.0f;
					if (Ui::Button("Send", quarter, Ui::ButtonPrimary, 28)) m_s2t.SendDraft();
					ImGui::SameLine(0, 8);
					if (Ui::Button("Clear input", quarter, Ui::ButtonQuiet, 28)) m_s2t.ClearDraft();
					ImGui::SameLine(0, 8);
					if (Ui::Button("Undo", quarter, Ui::ButtonQuiet, 28)) m_s2t.Undo();
					ImGui::SameLine(0, 8);
					if (Ui::Button("Refresh", quarter, Ui::ButtonSubtle, 28)) m_s2t.RefreshDraft();
				}
				else
				{
					float half = (available - 8.0f) / 2.0f;
					if (Ui::Button("Send", half, Ui::ButtonPrimary, 28)) m_s2t.SendDraft();
					ImGui::SameLine(0, 8);
					if (Ui::Button("Clear input", half, Ui::ButtonQuiet, 28)) m_s2t.ClearDraft();
					ImGui::Dummy(ImVec2(0, 4));
					if (Ui::Button("Undo", half, Ui::ButtonQuiet, 28)) m_s2t.Undo();
					ImGui::SameLine(0, 8);
					if (Ui::Button("Refresh", half, Ui::ButtonSubtle, 28)) m_s2t.RefreshDraft();
				}
				Ui::HelpText("Send presses Enter in Discord. Clear input only clears the current message box; it never deletes sent messages.");
			}
			Ui::EndCard();

			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##s2t_commands");
			Ui::CardHeader("Voice commands", "Natural wording and different Russian endings are accepted");
			{
				Ui::KeyValue("Send", "отправь сообщение / отправь соо", true);
				Ui::KeyValue("Delete words", "удали последние 3 слова", true);
				Ui::KeyValue("Clear input", "удали все / очисти текст", true);
				Ui::KeyValue("Format", "сделай жирным слово привет", true);
				Ui::KeyValue("Format letter", "выдели букву и жирным", true);
				Ui::KeyValue("Replace", "замени слово привет на пока", true);
				Ui::KeyValue("Generate", "найди инфу о том как устроен харнесс агент", true);
				Ui::Divider();
				Ui::HelpText("Formatting supports bold, italic, underline, strike, spoiler and mono, including a single letter inside a word. 'удали все' clears every dictated character in the Discord input, not channel history.");
			}
			Ui::EndCard();

			ImGui::TableNextColumn();
			ImGui::Dummy(ImVec2(0, 0));
			ImGui::TableNextColumn();

			Ui::BeginCard("##s2t_engine");
			Ui::CardHeader("Engine", "Capture, speech-to-text and insertion");
			{
				if (Ui::Button(running ? "Stop dictation" : "Start dictation", 140, running ? Ui::ButtonDanger : Ui::ButtonPrimary, 30))
				{
					m_s2t_cfg = cfg;
					m_s2t.SetConfig(cfg);
					m_s2t.SaveConfig();
					if (running) m_s2t.Stop();
					else StartS2t();
				}
				ImGui::Dummy(ImVec2(0, 6));
				if (running) { m_s2t_bind_wait = false; m_s2t_bind_modifier = 0; Ui::HelpText("Stop dictation to change capture settings."); }
				ImGui::BeginDisabled(running);
				Ui::FieldLabel("Listening mode");
				const char* modes[] = { "Always listening", "Hold to talk" };
				if (Ui::Combo("##s2t_mode", &cfg.m_mode, modes, 2, -1))
				{
					if (cfg.m_mode == 1) cfg.m_bind = true;
					dirty = true;
				}
				if (cfg.m_mode == 1)
				{
					Ui::FieldLabel("Hotkey");
					if (m_s2t_bind_wait)
					{
						ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(Ui::Accent), "Press a key, mouse side button, or a modifier...");
						bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
						bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
						bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
						bool bound = false;
						for (int vk = 1; vk < 255; vk++)
						{
							if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON) continue;
							if (vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL) continue;
							if (vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU) continue;
							if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT) continue;
							if (GetAsyncKeyState(vk) & 0x8000)
							{
								cfg.m_hotkey = vk;
								cfg.m_ctrl = ctrl;
								cfg.m_alt = alt;
								cfg.m_shift = shift;
								cfg.m_bind = true;
								m_s2t_bind_wait = false;
								m_s2t_bind_modifier = 0;
								dirty = true;
								bound = true;
								break;
							}
						}
						if (!bound)
						{
							int held = ctrl ? VK_CONTROL : (alt ? VK_MENU : (shift ? VK_SHIFT : 0));
							if (held && m_s2t_bind_modifier == 0) m_s2t_bind_modifier = held;
							if (!ctrl && !alt && !shift && m_s2t_bind_modifier != 0)
							{
								cfg.m_hotkey = m_s2t_bind_modifier;
								cfg.m_ctrl = false;
								cfg.m_alt = false;
								cfg.m_shift = false;
								cfg.m_bind = true;
								m_s2t_bind_wait = false;
								m_s2t_bind_modifier = 0;
								dirty = true;
							}
						}
					}
					else
					{
						if (Ui::Button("Bind a key", 110, Ui::ButtonSubtle, 26)) { m_s2t_bind_wait = true; m_s2t_bind_modifier = 0; }
						ImGui::SameLine(0, 8);
						if (g_font_small) ImGui::TextDisabled("%s", st.m_hotkey.empty() ? "not set" : st.m_hotkey.c_str());
					}
				}
				else Ui::HelpText("Every phrase is transcribed and appended to the Discord input. Nothing is sent until you say the send command.");
				Ui::Divider();
				Ui::FieldLabel("Microphone");
				{
					std::vector<std::string> names;
					std::vector<const char*> items;
					int selected = 0;
					for (size_t i = 0; i < m_s2t_devices.size(); i++)
					{
						names.push_back(m_s2t_devices[i].second);
						if (m_s2t_devices[i].first == cfg.m_device) selected = (int)i;
					}
					for (size_t i = 0; i < names.size(); i++) items.push_back(names[i].c_str());
					if (Ui::Combo("##s2t_device", &selected, items.data(), (int)items.size(), -1))
					{
						cfg.m_device = selected >= 0 && selected < (int)m_s2t_devices.size() ? m_s2t_devices[selected].first : std::string();
						strncpy_s(m_s2t_device, cfg.m_device.c_str(), sizeof(m_s2t_device) - 1);
						dirty = true;
					}
					if (Ui::Button("Reload devices", 120, Ui::ButtonSubtle, 24)) m_s2t_devices_loaded = false;
				}
				Ui::FieldLabel("Language");
				if (Ui::InputText("##s2t_lang", m_s2t_language, sizeof(m_s2t_language), "ru")) { cfg.m_language = m_s2t_language; dirty = true; }
				Ui::FieldLabel("Speech provider");
				{
					auto providers = m_store.Responder()->Llm().Providers();
					int active = m_store.Responder()->Llm().ActiveProvider();
					std::string active_name = (active >= 0 && (size_t)active < providers.size()) ? providers[active].m_name : "active provider";
					std::vector<std::string> labels;
					labels.push_back("Active provider (" + active_name + ")");
					for (const auto& provider : providers) labels.push_back(provider.m_name);
					std::vector<const char*> items;
					for (const std::string& label : labels) items.push_back(label.c_str());
					int selected = 0;
					for (size_t i = 0; i < providers.size(); i++)
						if (!cfg.m_stt_provider.empty() && providers[i].m_name == cfg.m_stt_provider) selected = (int)i + 1;
					if (Ui::Combo("##s2t_stt_provider", &selected, items.data(), (int)items.size(), -1))
					{
						cfg.m_stt_provider = selected <= 0 ? std::string() : providers[selected - 1].m_name;
						dirty = true;
					}
					Ui::HelpText("Provider used for audio transcription. It must support /audio/transcriptions and the speech model below.");
				}
				Ui::FieldLabel("Speech model");
				if (Ui::InputText("##s2t_stt", m_s2t_stt_model, sizeof(m_s2t_stt_model), "whisper-1")) { cfg.m_stt_model = m_s2t_stt_model; dirty = true; }
				Ui::FieldLabel("LLM model");
				if (Ui::InputText("##s2t_llm", m_s2t_llm_model, sizeof(m_s2t_llm_model), "active provider default")) { cfg.m_llm_model = m_s2t_llm_model; dirty = true; }
				Ui::FieldLabel("Account");
				if (Ui::InputText("##s2t_account", m_s2t_account, sizeof(m_s2t_account), cfg.m_account.empty() ? "active account" : "account id")) { cfg.m_account = m_s2t_account; dirty = true; }
				Ui::FieldLabel("Channel override");
				if (Ui::InputText("##s2t_channel", m_s2t_manual, sizeof(m_s2t_manual), "auto-detect from Discord")) { cfg.m_manual_channel = m_s2t_manual; dirty = true; }
				Ui::HelpText("Leave empty to follow the channel you currently have open in Discord. Detection reads the local Discord client and can lag a few seconds.");
				ImGui::EndDisabled();
			}
			Ui::EndCard();

			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##s2t_behavior");
			Ui::CardHeader("Behavior", "Insertion and formatting");
			{
				if (Ui::ToggleRow("##s2t_focus", "Focus Discord", "Bring the Discord window forward before injecting text", &cfg.m_focus_discord)) dirty = true;
				if (Ui::ToggleRow("##s2t_punct", "Russian punctuation", "Convert 'запятая' and 'точка' into punctuation", &cfg.m_punctuation)) dirty = true;
				if (Ui::ToggleRow("##s2t_enter", "Ctrl+Enter to send", "Use Discord's Ctrl+Enter send shortcut", &cfg.m_ctrl_enter)) dirty = true;
				if (Ui::ToggleRow("##s2t_auto", "Start with the app", "Start dictation automatically after the account is ready", &cfg.m_auto_start)) dirty = true;
				Ui::Divider();
				Ui::FieldLabel("Recognition vocabulary");
				if (Ui::InputText("##s2t_prompt", m_s2t_prompt, sizeof(m_s2t_prompt), "Names and terms separated by commas")) { cfg.m_prompt = m_s2t_prompt; dirty = true; }
				Ui::HelpText("Add server slang, nicknames and product names to improve recognition. Do not put instructions here.");
			}
			Ui::EndCard();

			ImGui::Dummy(ImVec2(0, 12));
			Ui::BeginCard("##s2t_actions");
			Ui::CardHeader("Session", "");
			{
				Ui::KeyValue("Config", m_s2t.ConfigPath().c_str(), true);
				Ui::KeyValue("Channel id", st.m_channel_id.empty() ? "not detected" : st.m_channel_id.c_str(), true);
				if (Ui::Button("Save settings", 118, Ui::ButtonNormal, 26)) dirty = true;
				ImGui::SameLine(0, 8);
				if (Ui::Button("Refresh channel", 122, Ui::ButtonSubtle, 26)) m_s2t.RefreshChannel();
				if (running) Ui::HelpText("Stop dictation before changing the microphone or mode.");
			}
			Ui::EndCard();
		}
		ImGui::EndTable();
		ImGui::PopStyleVar();
		if (dirty)
		{
			m_s2t_cfg = cfg;
			m_s2t.SetConfig(cfg);
			m_s2t.SaveConfig();
		}
	}
}