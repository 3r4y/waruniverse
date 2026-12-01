<h1 align="center">waruniverse</h1>

<p align="center"><i>War Universe 1.233.0 internals: Java ship data in a C++ overlay</i></p>

I made this bot in 2025, starting from [UniversalHookX](https://github.com/bruhmoment21/UniversalHookX/tree/1e5496720c0493a9b79360fb82f8cca512eff956). The ImGui panel shows the ships sampled from the Java client, their world coordinates, and a short history of ships observed dead.

Write-up: [Reverse Engineering "War Universe"](https://3r4y.github.io/posts/waruniversereverseengineering/#ship-data)

The source is in `UniversalHookX/`. Prebuilt DLLs, game files and personal Visual Studio settings are not included.

## Demos

### Ship cards

https://github.com/user-attachments/assets/399c5872-6965-42b4-995e-c2c7ac4c6394

The v1.0 Ships tab, before and after starting the bot.

### Early console

https://github.com/user-attachments/assets/4636be33-f2e0-4d6f-bc12-24162a14ac68

An early combat test with the console beside the game.

### Attack panel, v1.3

https://github.com/user-attachments/assets/cce452c0-07ff-4b7e-a50b-e0ea63f1f5d2

The panel is on the right. The hit and miss indicators come from the game.

### Menu closed

https://github.com/user-attachments/assets/f303802f-567f-43ee-bb43-7ff36f4690c7

Fourteen seconds from one fight, without cuts. [Watch the 71-second recap](https://3r4y.github.io/posts/waruniversereverseengineering/recap.mp4).

## Ship data

[`ShipData`](UniversalHookX/src/jni/jni_manager.hpp) stores one ship sample. This is the original declaration with comments omitted.

```cpp
struct ShipData {
  int shipId = -1;
  int playerId = -1;
  int shipType = -1;
  int factionId = -1;
  int paramE = -1;
  int paramI = -1;
  float worldX = 0.0f;
  float worldY = 0.0f;
  float screenX = 0.0f;
  float screenY = 0.0f;
  bool isLocalPlayer = false;
  bool isDead = false;
  bool isPlayer = false;
  std::string playerName = "Unknown";
  std::string clanName = "";
  std::string factionName = "Unknown";
  DWORD deathTime = 0;
};
```

`shipId` and `playerId` are separate values. `isPlayer` is inferred from faction membership; the Debug tab still shows `paramE` and `paramI`. `deathTime` is the local tick when the ID entered the dead-ship history.

### Faction names

[`GetFactionName`](UniversalHookX/src/jni/jni_manager.cpp#L69-L72) supplies the label on the card. A faction ID outside 1 through 3 is displayed as `Unknown`.

```cpp
static const char* GetFactionName(int factionId) {
  static const char* factions[] = {"Unknown", "Vega", "Solar", "Orion"};
  return (factionId >= 1 && factionId <= 3) ? factions[factionId] : factions[0];
}
```

### Pilot names

[`ReadStringField`](UniversalHookX/src/jni/jni_manager.cpp#L87-L93) copies the characters into a C++ string before releasing the JNI buffer.

```cpp
const char* str = env->GetStringUTFChars((jstring)strObj, nullptr);
std::string result = str ? str : "";
if (str) env->ReleaseStringUTFChars((jstring)strObj, str);

env->DeleteLocalRef(strObj);
env->DeleteLocalRef(aA_obj);
return result;
```

### Card coordinates

[`DrawShipCard`](UniversalHookX/src/menu/menu.cpp#L161-L165) formats the world coordinates as whole numbers for display. The stored coordinates stay as floats.

```cpp
char coordsText[64];
snprintf(coordsText, sizeof(coordsText), "X: %.0f  Y: %.0f", ship.worldX, ship.worldY);
```

## Layout

| Path | Contents |
| --- | --- |
| [`UniversalHookX.sln`](UniversalHookX.sln) | Original Visual Studio solution. |
| [`UniversalHookX/src/jni/`](UniversalHookX/src/jni/) | JNI bindings, ship snapshots and history. |
| [`UniversalHookX/src/menu/`](UniversalHookX/src/menu/) | ImGui cards, settings and debug views. |
| [`UniversalHookX/src/dependencies/`](UniversalHookX/src/dependencies/) | Bundled Dear ImGui and MinHook. |
