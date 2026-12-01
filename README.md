<h1 align="center">waruniverse</h1>

<p align="center"><i>War Universe 1.233.0 internals: Java ship data in a C++ overlay</i></p>

I made this bot in 2025, starting from [UniversalHookX](https://github.com/bruhmoment21/UniversalHookX/tree/1e5496720c0493a9b79360fb82f8cca512eff956). The ImGui panel shows the ships sampled from the Java client, their world coordinates, and a short history of ships observed dead.

Write-up: [Reverse Engineering "War Universe"](https://3r4y.github.io/posts/waruniversereverseengineering/#ship-data)

The source is in `UniversalHookX/`. Prebuilt DLLs, game files and personal Visual Studio settings are not included.

## Demos

### Ship cards

[![Seven ship cards with the local ship outlined in green](https://3r4y.github.io/posts/waruniversereverseengineering/ships.png)](https://3r4y.github.io/posts/waruniversereverseengineering/ship-cards.mp4)

The two `Hyper|Jenta` cards share a name and have different world coordinates. Click the image for the v1.0 Ships tab recording.

### Early console

[![Console output with ship IDs, pilot names and null drone arrays](https://3r4y.github.io/posts/waruniversereverseengineering/console.png)](https://3r4y.github.io/posts/waruniversereverseengineering/console-test.mp4)

The console keeps printing pilot names even when the drone array is null. The image links to an early combat recording with the console open.

### Attack panel, v1.3

[![The Attack tab beside the War Universe client during a fight](https://3r4y.github.io/posts/waruniversereverseengineering/media/wide/attack-panel-wide.png)](https://3r4y.github.io/posts/waruniversereverseengineering/attack-panel.mp4)

The panel is on the right. The hit and miss indicators come from the game.

### Menu closed

[![The same client view during a fight with the overlay menu closed](https://3r4y.github.io/posts/waruniversereverseengineering/media/wide/combat-hit-wide.png)](https://3r4y.github.io/posts/waruniversereverseengineering/combat.mp4)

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
