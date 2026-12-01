#pragma once

#include <Windows.h>
#include <jni.h>
#include <string>
#include <vector>

namespace JNI {
    // A native copy of one ship sample.
    struct ShipData {
        int shipId = -1;  // xD.b()
        int playerId = -1;  // xD.c()
        int shipType = -1;  // xD.d()
        int factionId = -1;  // xD.u()
        int paramE = -1;  // xD.e()
        int paramI = -1;  // xD.i()
        float worldX = 0.0f;  // xD.f()
        float worldY = 0.0f;  // xD.g()
        float screenX = 0.0f;  // xD.getX()
        float screenY = 0.0f;  // xD.getY()
        bool isLocalPlayer = false;  // xD.A()
        bool isDead = false;  // xD.p()
        bool isPlayer = false;  // Inferred from factionId in ReadShipData.
        std::string playerName = "Unknown";  // xF.F
        std::string clanName = "";  // xF.G
        std::string factionName = "Unknown";
        DWORD deathTime = 0;  // Tick when the ID entered the dead-ship history.
    };

    struct PlayerData {
        bool isValid = false;
        ShipData ship;
        std::string status = "Not Connected";
    };

    struct AttackData {
        bool hasTarget = false;
        ShipData target;
        DWORD lastAttackTime = 0;
    };

    bool Initialize();
    
    // Runs from the render loop, including when the menu is hidden.
    void Update();
    
    const PlayerData& GetPlayerData();
    
    // The snapshot considers at most the first 50 entries of the client list.
    const std::vector<ShipData>& GetAllShips();
    
    const AttackData& GetAttackData();
    
    const std::vector<ShipData>& GetDeadShips();
    
    bool SelectTarget(jobject targetShip);
    bool StartAttack();
    bool AttackShip(int shipId);
    
    void Shutdown();
}  // namespace JNI
