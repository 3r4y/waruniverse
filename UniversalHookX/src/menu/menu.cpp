#include "menu.hpp"

#include "../dependencies/imgui/imgui.h"
#include "../dependencies/imgui/imgui_impl_win32.h"
#include "../jni/jni_manager.hpp"

namespace ig = ImGui;

namespace Menu {
    static int g_selectedTab = 0;  // Ships, Attack, Dead, Settings, Debug.
    
    static float g_attackDistance = 5000.0f;
    static bool g_filterNPC = true;
    static bool g_filterPlayer = false;
    static bool g_filterVega = false;
    static bool g_filterSolar = false;
    static bool g_filterOrion = false;
    static char g_playerNameFilter[128] = "";
    static bool g_attackActive = false;
    static int g_attackMode = 1;
    static int g_currentTargetId = -1;
    static DWORD g_lastAttackTime = 0;
    
    static int g_selectedHotkey = 0;  // Same order as the keys in WndProc.
    static const char* HOTKEY_NAMES[] = {"INSERT", "HOME", "DELETE", "`", "TAB"};
    
    int GetSelectedHotkey() {
        return g_selectedHotkey;
    }
    
    static bool IsValidTarget(const JNI::ShipData& ship) {
        if (ship.isLocalPlayer || ship.isDead) return false;
        if (!ship.isPlayer && !g_filterNPC) return false;
        if (ship.isPlayer && !g_filterPlayer) return false;
        
        if (g_filterVega || g_filterSolar || g_filterOrion) {
            if (!(g_filterVega && ship.factionId == 1) &&
                !(g_filterSolar && ship.factionId == 2) &&
                !(g_filterOrion && ship.factionId == 3)) {
                return false;
            }
        }
        
        if (strlen(g_playerNameFilter) > 0 && 
            ship.playerName.find(g_playerNameFilter) == std::string::npos) {
            return false;
        }
        
        return true;
    }
    
    static int FindNearestTarget(const JNI::PlayerData& player) {
        const std::vector<JNI::ShipData>& allShips = JNI::GetAllShips();
        float nearestDist = g_attackDistance + 1.0f;
        int nearestShipId = -1;
        
        for (const auto& ship : allShips) {
            if (!IsValidTarget(ship)) continue;
            
            float dx = ship.worldX - player.ship.worldX;
            float dy = ship.worldY - player.ship.worldY;
            float dist = sqrtf(dx*dx + dy*dy);
            
            if (dist <= g_attackDistance && dist < nearestDist) {
                nearestDist = dist;
                nearestShipId = ship.shipId;
            }
        }
        
        return nearestShipId;
    }
    
    static bool IsTargetAlive(int targetId) {
        const std::vector<JNI::ShipData>& allShips = JNI::GetAllShips();
        for (const auto& ship : allShips) {
            if (ship.shipId == targetId && !ship.isDead) {
                return true;
            }
        }
        return false;
    }
    
    static void DrawShipCard(const JNI::ShipData& ship, const JNI::PlayerData& player, float cardWidth, float cardHeight) {
        bool isFriendly = (ship.factionId == player.ship.factionId && player.isValid);
        
        ImVec4 cardColor;
        ImVec4 textColor = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
        
        if (ship.isLocalPlayer) {
            cardColor = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
            textColor = ImVec4(0.4f, 1.0f, 0.4f, 1.0f);
        } else if (ship.isPlayer) {
            if (ship.factionId == 1) cardColor = ImVec4(0.15f, 0.25f, 0.4f, 1.0f);
            else if (ship.factionId == 2) cardColor = ImVec4(0.4f, 0.25f, 0.15f, 1.0f);
            else if (ship.factionId == 3) cardColor = ImVec4(0.2f, 0.35f, 0.2f, 1.0f);
            else cardColor = ImVec4(0.2f, 0.2f, 0.2f, 1.0f);
            
            if (!isFriendly) {
                textColor = ImVec4(1.0f, 0.4f, 0.4f, 1.0f);
            }
        } else {
            cardColor = ImVec4(0.18f, 0.18f, 0.18f, 1.0f);
            textColor = ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
        }
        
        ImVec2 cursorPos = ig::GetCursorScreenPos();
        ImDrawList* drawList = ig::GetWindowDrawList();
        
        drawList->AddRectFilled(
            cursorPos,
            ImVec2(cursorPos.x + cardWidth, cursorPos.y + cardHeight),
            ig::GetColorU32(cardColor),
            6.0f
        );
        
        ImVec4 borderColor = ship.isLocalPlayer ? ImVec4(0.5f, 1.0f, 0.5f, 1.0f) : ImVec4(0.3f, 0.3f, 0.3f, 1.0f);
        drawList->AddRect(
            cursorPos,
            ImVec2(cursorPos.x + cardWidth, cursorPos.y + cardHeight),
            ig::GetColorU32(borderColor),
            6.0f,
            0,
            ship.isLocalPlayer ? 2.5f : 1.0f
        );
        
        // Advance ImGui's layout past the custom drawing.
        ig::Dummy(ImVec2(cardWidth, cardHeight));
        
        if (!ship.isLocalPlayer && ig::IsItemHovered()) {
            ig::SetTooltip("Click to attack this target");
            if (ig::IsMouseClicked(0)) {
                JNI::AttackShip(ship.shipId);
            }
        }
        
        ImVec2 textPos = ImVec2(cursorPos.x + 10, cursorPos.y + 8);
        
        ig::PushStyleColor(ImGuiCol_Text, textColor);
        drawList->AddText(ig::GetFont(), ig::GetFontSize() * 1.15f, textPos,
            ig::GetColorU32(textColor),
            ship.isLocalPlayer ? "You" : (ship.isPlayer ? "Player" : "NPC"));
        
        textPos.y += ig::GetFontSize() * 1.15f + 4;
        
        std::string displayName = ship.playerName;
        if (displayName.length() > 18) {
            displayName = displayName.substr(0, 15) + "...";
        }
        drawList->AddText(ig::GetFont(), ig::GetFontSize() * 0.9f, textPos,
            ig::GetColorU32(ImVec4(0.9f, 0.9f, 0.9f, 1.0f)),
            displayName.c_str());
        
        textPos.y += ig::GetFontSize() * 0.9f + 2;
        
        drawList->AddText(ig::GetFont(), ig::GetFontSize() * 0.8f, textPos,
            ig::GetColorU32(ImVec4(0.7f, 0.7f, 0.7f, 1.0f)),
            ship.factionName.c_str());
        
        textPos.y += ig::GetFontSize() * 0.8f + 6;
        
        char coordsText[64];
        snprintf(coordsText, sizeof(coordsText), "X: %.0f  Y: %.0f", ship.worldX, ship.worldY);
        drawList->AddText(ig::GetFont(), ig::GetFontSize() * 0.75f, textPos,
            ig::GetColorU32(ImVec4(0.6f, 0.6f, 0.6f, 1.0f)),
            coordsText);
        
        ig::PopStyleColor();
    }
    
    void InitializeContext(HWND hwnd) {
        if (ig::GetCurrentContext())
            return;

        ImGui::CreateContext();
        ImGui_ImplWin32_Init(hwnd);

        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = io.LogFilename = nullptr;

        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 8.0f;
        style.FrameRounding = 4.0f;
        style.ChildRounding = 6.0f;
        style.GrabRounding = 4.0f;
        style.ScrollbarRounding = 4.0f;
        style.WindowPadding = ImVec2(10, 10);
        style.FramePadding = ImVec2(8, 4);
        style.ItemSpacing = ImVec2(8, 8);
        
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.10f, 0.10f, 0.10f, 0.98f);
        style.Colors[ImGuiCol_ChildBg] = ImVec4(0.13f, 0.13f, 0.13f, 1.0f);
        style.Colors[ImGuiCol_Border] = ImVec4(0.30f, 0.30f, 0.30f, 1.0f);
        style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        style.Colors[ImGuiCol_FrameBg] = ImVec4(0.18f, 0.18f, 0.18f, 1.0f);
        style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.25f, 0.25f, 0.25f, 1.0f);
        style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.32f, 0.32f, 0.32f, 1.0f);
        style.Colors[ImGuiCol_TitleBg] = ImVec4(0.08f, 0.08f, 0.08f, 1.0f);
        style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.12f, 0.12f, 0.12f, 1.0f);
        style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.08f, 0.08f, 0.08f, 1.0f);
        style.Colors[ImGuiCol_MenuBarBg] = ImVec4(0.10f, 0.10f, 0.10f, 1.0f);
        style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.12f, 0.12f, 0.12f, 1.0f);
        style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.40f, 0.40f, 0.40f, 1.0f);
        style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.50f, 0.50f, 0.50f, 1.0f);
        style.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.60f, 0.60f, 0.60f, 1.0f);
        style.Colors[ImGuiCol_CheckMark] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
        style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.75f, 0.75f, 0.75f, 1.0f);
        style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.95f, 0.95f, 0.95f, 1.0f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.22f, 0.22f, 0.22f, 1.0f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.32f, 0.32f, 0.32f, 1.0f);
        style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.42f, 0.42f, 0.42f, 1.0f);
        style.Colors[ImGuiCol_Header] = ImVec4(0.25f, 0.25f, 0.25f, 1.0f);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.35f, 0.35f, 0.35f, 1.0f);
        style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.45f, 0.45f, 0.45f, 1.0f);
        style.Colors[ImGuiCol_Separator] = ImVec4(0.25f, 0.25f, 0.25f, 1.0f);
        style.Colors[ImGuiCol_SeparatorHovered] = ImVec4(0.35f, 0.35f, 0.35f, 1.0f);
        style.Colors[ImGuiCol_SeparatorActive] = ImVec4(0.45f, 0.45f, 0.45f, 1.0f);
        style.Colors[ImGuiCol_Text] = ImVec4(0.95f, 0.95f, 0.95f, 1.0f);
        style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.50f, 1.0f);
        style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(0.40f, 0.40f, 0.40f, 1.0f);
        style.Colors[ImGuiCol_ResizeGrip] = ImVec4(0.35f, 0.35f, 0.35f, 1.0f);
        style.Colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.50f, 0.50f, 0.50f, 1.0f);
        style.Colors[ImGuiCol_ResizeGripActive] = ImVec4(0.65f, 0.65f, 0.65f, 1.0f);
        style.Colors[ImGuiCol_Tab] = ImVec4(0.18f, 0.18f, 0.18f, 1.0f);
        style.Colors[ImGuiCol_TabHovered] = ImVec4(0.30f, 0.30f, 0.30f, 1.0f);
        style.Colors[ImGuiCol_TabActive] = ImVec4(0.28f, 0.28f, 0.28f, 1.0f);
        style.Colors[ImGuiCol_TabUnfocused] = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
        style.Colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.20f, 0.20f, 0.20f, 1.0f);
    }

    void Render() {
        // Refresh the snapshot even when the menu is hidden.
        JNI::Update();
        const JNI::PlayerData& player = JNI::GetPlayerData();
        
        if (g_attackActive && player.isValid) {
            DWORD now = GetTickCount();
            bool needNewTarget = false;
            
            if (g_attackMode == 1) {
                if (g_currentTargetId == -1) {
                    needNewTarget = true;
                } else {
                    const std::vector<JNI::ShipData>& allShips = JNI::GetAllShips();
                    bool targetAlive = false;
                    
                    for (const auto& ship : allShips) {
                        if (ship.shipId == g_currentTargetId && !ship.isDead) {
                            targetAlive = true;
                            break;
                        }
                    }
                    
                    if (!targetAlive) {
                        needNewTarget = true;
                    }
                }
            } else {
                if ((now - g_lastAttackTime > 1000)) {
                    needNewTarget = true;
                }
            }
            
            if (needNewTarget && (now - g_lastAttackTime > 1000)) {
                int nearestShipId = FindNearestTarget(player);
                
                if (nearestShipId != -1) {
                    if (JNI::AttackShip(nearestShipId)) {
                        g_currentTargetId = nearestShipId;
                        g_lastAttackTime = now;
                    }
                } else {
                    g_currentTargetId = -1;
                }
            }
        }
        
        if (!bShowMenu)
            return;

        ig::SetNextWindowSize(ImVec2(800, 600), ImGuiCond_FirstUseEver);
        if (ig::Begin("WarUniverse", &bShowMenu, ImGuiWindowFlags_NoCollapse)) {
            
            ImVec2 windowSize = ig::GetContentRegionAvail();
            float sidebarWidth = 140.0f;
            float contentWidth = windowSize.x - sidebarWidth - 10.0f;
            
            ig::BeginChild("LeftSidebar", ImVec2(sidebarWidth, windowSize.y), true, ImGuiWindowFlags_NoScrollbar);
            
            ig::BeginChild("TabButtons", ImVec2(0, -60), false, ImGuiWindowFlags_NoScrollbar);
            const char* tabs[] = {"Ships", "Attack", "Dead", "Settings", "Debug"};
            for (int i = 0; i < 5; i++) {
                if (g_selectedTab == i) {
                    ig::PushStyleColor(ImGuiCol_Button, ImVec4(0.35f, 0.35f, 0.35f, 1.0f));
                    ig::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                } else {
                    ig::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.20f, 0.20f, 1.0f));
                    ig::PushStyleColor(ImGuiCol_Text, ImVec4(0.70f, 0.70f, 0.70f, 1.0f));
                }
                
                if (ig::Button(tabs[i], ImVec2(-1, 45))) {
                    g_selectedTab = i;
                }
                
                ig::PopStyleColor(2);
            }
            ig::EndChild();
            
            ig::Separator();
            if (g_attackActive) {
                ig::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.15f, 0.15f, 1.0f));
                ig::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.75f, 0.20f, 0.20f, 1.0f));
                ig::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.85f, 0.10f, 0.10f, 1.0f));
                ig::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                if (ig::Button("Stop bot", ImVec2(-1, 50))) {
                    g_attackActive = false;
                    g_currentTargetId = -1;
                }
                ig::PopStyleColor(4);
            } else {
                ig::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.65f, 0.15f, 1.0f));
                ig::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.75f, 0.20f, 1.0f));
                ig::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.10f, 0.85f, 0.10f, 1.0f));
                ig::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));
                if (ig::Button("Start bot", ImVec2(-1, 50))) {
                    g_attackActive = true;
                }
                ig::PopStyleColor(4);
            }
            
            ig::EndChild();
            
            ig::SameLine();
            
            ig::BeginChild("ContentArea", ImVec2(contentWidth, windowSize.y), true);
            
            if (g_selectedTab == 0) {
                const std::vector<JNI::ShipData>& ships = JNI::GetAllShips();
                
                ig::SetWindowFontScale(1.15f);
                ig::Text("Ships in World: %d", (int)ships.size());
                ig::SetWindowFontScale(1.0f);
                ig::Separator();
                ig::Spacing();
                
                if (ships.empty()) {
                    ig::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "No ships detected");
                } else {
                    ImVec2 availSpace = ig::GetContentRegionAvail();
                    float cardWidth = 180.0f;
                    float cardHeight = 110.0f;
                    float spacing = 8.0f;
                    int cardsPerRow = (int)((availSpace.x + spacing) / (cardWidth + spacing));
                    if (cardsPerRow < 1) cardsPerRow = 1;
                    
                    for (size_t i = 0; i < ships.size(); i++) {
                        const JNI::ShipData& ship = ships[i];
                        
                        ig::PushID((int)i);
                        DrawShipCard(ship, player, cardWidth, cardHeight);
                        
                        if ((i + 1) % cardsPerRow != 0 && (i + 1) < ships.size()) {
                            ig::SameLine(0, spacing);
                        }
                        
                        ig::PopID();
                    }
                }
            }
            
            else if (g_selectedTab == 1) {
                const JNI::PlayerData& player = JNI::GetPlayerData();
                
                ig::Text("Attack distance");
                ig::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.25f, 0.25f, 0.25f, 1.0f));
                ig::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
                ig::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0.8f, 0.8f, 0.8f, 1.0f));
                ig::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                ig::SliderFloat("##AttackDistance", &g_attackDistance, 1000.0f, 15000.0f, "%.0f");
                ig::PopStyleColor(4);
                
                ig::Spacing();
                ig::Separator();
                ig::Spacing();
                
                ig::Text("Target type");
                ig::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.25f, 0.25f, 0.25f, 1.0f));
                ig::PushStyleColor(ImGuiCol_CheckMark, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                ig::Checkbox("NPCs / AI", &g_filterNPC);
                ig::SameLine();
                ig::Checkbox("Players", &g_filterPlayer);
                ig::PopStyleColor(2);
                
                ig::Spacing();
                ig::Separator();
                ig::Spacing();
                
                ig::Text("Faction");
                ig::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.25f, 0.25f, 0.25f, 1.0f));
                ig::PushStyleColor(ImGuiCol_CheckMark, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                ig::Checkbox("Vega", &g_filterVega);
                ig::SameLine();
                ig::Checkbox("Solar", &g_filterSolar);
                ig::SameLine();
                ig::Checkbox("Orion", &g_filterOrion);
                ig::PopStyleColor(2);
                
                ig::Spacing();
                ig::Separator();
                ig::Spacing();
                
                ig::Text("Player name");
                ig::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.25f, 0.25f, 0.25f, 1.0f));
                ig::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
                ig::InputText("##NameFilter", g_playerNameFilter, sizeof(g_playerNameFilter));
                ig::PopStyleColor(2);
                ig::TextColored(ImVec4(0.85f, 0.85f, 0.85f, 1.0f), "Leave empty to attack all");
                
                ig::Spacing();
                ig::Separator();
                ig::Spacing();
                
                ig::Text("Mode");
                ig::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.25f, 0.25f, 0.25f, 1.0f));
                ig::RadioButton("Attack until target dies", &g_attackMode, 1);
                ig::RadioButton("Attack until stopped", &g_attackMode, 0);
                ig::PopStyleColor();
                
                ig::Spacing();
                ig::Separator();
                ig::Spacing();
                
                ig::Text("Status");
                if (g_attackActive) {
                    ig::SameLine();
                    ig::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Active");
                } else {
                    ig::SameLine();
                    ig::TextColored(ImVec4(0.85f, 0.85f, 0.85f, 1.0f), "Inactive");
                }
                
                if (g_currentTargetId != -1) {
                    ig::Text("Target ID: %d", g_currentTargetId);
                }
                
                ig::Spacing();
                ig::Separator();
                ig::Spacing();
                
                ig::Text("Current target ID: %d", g_currentTargetId);
                ig::Text("Distance range: %.0f", g_attackDistance);
                
                ig::Separator();
                    
                    const JNI::AttackData& attackData = JNI::GetAttackData();
                    if (attackData.hasTarget) {
                        const JNI::ShipData& target = attackData.target;
                        
                        ig::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "Current game target");
                        ig::Separator();
                        
                        std::string targetDisplayName;
                        if (target.isPlayer) {
                            targetDisplayName = "Player - " + target.playerName;
                        } else {
                            targetDisplayName = "NPC/AI - " + target.playerName;
                        }
                        
                        ig::Text("Target: %s", targetDisplayName.c_str());
                        if (!target.clanName.empty()) {
                            ig::Text("Clan: %s", target.clanName.c_str());
                        }
                        ig::Text("Ship ID: %d", target.shipId);
                        ig::Text("Faction: %s (ID:%d)", target.factionName.c_str(), target.factionId);
                    }
                    
                    ig::EndChild();
                }
            
            else if (g_selectedTab == 2) {
                ig::BeginChild("DeadContent", ImVec2(0, 0), true);
                
                const std::vector<JNI::ShipData>& deadShips = JNI::GetDeadShips();
                
                ig::Text("Dead ships: %d", (int)deadShips.size());
                ig::Separator();
                
                if (deadShips.empty()) {
                    ig::TextColored(ImVec4(0.9f, 0.9f, 0.9f, 1.0f), "No dead ships logged yet");
                } else {
                    for (int i = (int)deadShips.size() - 1; i >= 0; i--) {
                        const JNI::ShipData& ship = deadShips[i];
                        
                        ig::PushID(i);
                        
                        std::string displayName;
                        if (ship.isPlayer) {
                            displayName = "Player - " + ship.playerName;
                        } else {
                            displayName = "NPC/AI - " + ship.playerName;
                        }
                
                        bool isOpen = ig::TreeNode("Node", "[DEAD] %s [ID:%d]", displayName.c_str(), ship.shipId);
                        
                        if (isOpen) {
                            ig::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "DESTROYED");
                            ig::Separator();
                            
                            DWORD timeSinceDeath = GetTickCount() - ship.deathTime;
                            ig::Text("Died %d ms ago", timeSinceDeath);
                            
                            ig::Separator();
                            ig::Text("Name: %s", ship.playerName.c_str());
                            if (!ship.clanName.empty()) {
                                ig::Text("Clan: %s", ship.clanName.c_str());
                            }
                            ig::Text("Ship ID: %d", ship.shipId);
                            ig::Text("Type: %s (e=%d, i=%d)", 
                                ship.isPlayer ? "Player" : "NPC/AI",
                                ship.paramE, ship.paramI);
                            ig::Text("Ship model: %d", ship.shipType);
                            
                            ig::Text("Faction: %s (ID:%d)", ship.factionName.c_str(), ship.factionId);
                            
                            if (ship.isPlayer) {
                                ig::Text("Player/Owner ID: %d %s", ship.playerId,
                                    ship.playerId == 1 ? "(Friendly)" :
                                    ship.playerId == 3 ? "(Enemy)" : "");
                            }
                            
                            ig::Separator();
                            ig::Text("Last known position:");
                            ig::Text("  World X: %.2f", ship.worldX);
                            ig::Text("  World Y: %.2f", ship.worldY);
                            ig::Text("  Screen X: %.2f", ship.screenX);
                            ig::Text("  Screen Y: %.2f", ship.screenY);
                            
                            ig::TreePop();
                        }
                        
                        ig::PopID();
                    }
                }
                
                ig::EndChild();
            }
            
            else if (g_selectedTab == 3) {
                ig::Text("Menu key");
                ig::Spacing();
                
                ig::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.25f, 0.25f, 0.25f, 1.0f));
                ig::RadioButton("INSERT Key", &g_selectedHotkey, 0);
                ig::RadioButton("HOME Key", &g_selectedHotkey, 1);
                ig::RadioButton("DELETE Key", &g_selectedHotkey, 2);
                ig::RadioButton("` (Backtick) Key", &g_selectedHotkey, 3);
                ig::RadioButton("TAB Key", &g_selectedHotkey, 4);
                ig::PopStyleColor();
                
                ig::Spacing();
                ig::Separator();
                ig::Spacing();
                
                ig::Text("Current: %s", HOTKEY_NAMES[g_selectedHotkey]);
            }
            
            else if (g_selectedTab == 4) {
                const JNI::PlayerData& debugPlayer = JNI::GetPlayerData();
                const std::vector<JNI::ShipData>& debugShips = JNI::GetAllShips();
                const JNI::AttackData& debugAttack = JNI::GetAttackData();
                
                ig::Text("JNI status");
                ig::Separator();
                ig::Text("Player valid: %s", debugPlayer.isValid ? "Yes" : "No");
                ig::Text("Total ships: %d", (int)debugShips.size());
                ig::Text("Has target: %s", debugAttack.hasTarget ? "Yes" : "No");
                
                ig::Spacing();
                ig::Separator();
                ig::Spacing();
                
                ig::Text("Java classes");
                ig::Separator();
                ig::Spacing();
                
                ig::Text("vD - WorldScreen");
                ig::Indent();
                ig::Text("Main game world manager");
                ig::Text("Field K: List<xD> - All ships");
                ig::Unindent();
                ig::Spacing();
                
                ig::Text("xD - Ship Object");
                ig::Indent();
                ig::Text("b() -> Ship ID");
                ig::Text("c() -> Player ID");
                ig::Text("d() -> Ship Type");
                ig::Text("u() -> Faction ID");
                ig::Text("f() -> World X");
                ig::Text("g() -> World Y");
                ig::Text("A() -> Is Local Player");
                ig::Text("p() -> Is Dead");
                ig::Unindent();
                ig::Spacing();
                
                ig::Text("xF - ShipData");
                ig::Indent();
                ig::Text("F: Player Name");
                ig::Text("G: Clan Name");
                ig::Unindent();
                ig::Spacing();
                
                ig::Text("jq - AttackManager");
                ig::Indent();
                ig::Text("z: Current target");
                ig::Text("g(xD) -> Select target");
                ig::Unindent();
                
                ig::Spacing();
                ig::Separator();
                ig::Spacing();
                
                ig::Text("Faction IDs");
                ig::Separator();
                ig::Text("ID 1: Vega");
                ig::Text("ID 2: Solar");
                ig::Text("ID 3: Orion");
                ig::Text("Other: NPC");
                
                ig::Spacing();
                ig::Separator();
                ig::Spacing();
                
                ig::Text("Live ship data");
                ig::Separator();
                
                if (!debugShips.empty()) {
                    ig::BeginChild("ShipDebugList", ImVec2(0, 300), true);
                    
                    for (size_t i = 0; i < debugShips.size(); i++) {
                        const JNI::ShipData& ship = debugShips[i];
                        
                        ig::PushID((int)i);
                        
                        bool isOpen = ig::TreeNode("ShipNode", "[%s] %s (ID: %d)", 
                            ship.isLocalPlayer ? "You" : (ship.isPlayer ? "Player" : "NPC"),
                            ship.playerName.c_str(),
                            ship.shipId);
                        
                        if (isOpen) {
                            ig::Indent();
                            ig::Text("Ship ID: %d", ship.shipId);
                            ig::Text("Player ID: %d", ship.playerId);
                            ig::Text("Ship type: %d", ship.shipType);
                            ig::Text("Faction: %d (%s)", ship.factionId, ship.factionName.c_str());
                            ig::Text("Param E: %d", ship.paramE);
                            ig::Text("Param I: %d", ship.paramI);
                            ig::Text("World: (%.2f, %.2f)", ship.worldX, ship.worldY);
                            ig::Text("Screen: (%.2f, %.2f)", ship.screenX, ship.screenY);
                            ig::Text("Player: %s", ship.isPlayer ? "Yes" : "No");
                            ig::Text("Local player: %s", ship.isLocalPlayer ? "Yes" : "No");
                            ig::Text("Dead: %s", ship.isDead ? "Yes" : "No");
                            ig::Unindent();
                            ig::TreePop();
                        }
                        
                        ig::PopID();
                    }
                    
                    ig::EndChild();
                }
                else {
                    ig::TextColored(ImVec4(0.9f, 0.9f, 0.9f, 1.0f), "No ships detected");
                }
                
                ig::EndChild();
            }
            
            ig::EndChild();
            
            ig::End();
        }
    }
}  // namespace Menu
