#include "jni_manager.hpp"
#include "../console/console.hpp"
#include <algorithm>
#include <unordered_set>

namespace JNI {
    static JavaVM* g_jvm = nullptr;
    
    static jclass cls_vD = nullptr;
    static jfieldID fid_vD_b = nullptr;  // Local player ship
    static jfieldID fid_vD_e = nullptr;  // ArrayList<xD> - all ships
    
    static jclass cls_xD = nullptr;
    static jmethodID mid_xD_A = nullptr;    // boolean A()
    static jmethodID mid_xD_b = nullptr;    // int b() - ship ID
    static jmethodID mid_xD_c = nullptr;    // int c() - player ID
    static jmethodID mid_xD_d = nullptr;    // int d() - ship type
    static jmethodID mid_xD_u = nullptr;    // int u() - faction ID
    static jmethodID mid_xD_p = nullptr;    // boolean p() - is dead
    static jmethodID mid_xD_m = nullptr;    // xD m() - current target
    static jmethodID mid_xD_e = nullptr;    // int e() - ship parameter 1
    static jmethodID mid_xD_i = nullptr;    // int i() - ship parameter 2
    static jmethodID mid_xD_f = nullptr;    // float f() - world X
    static jmethodID mid_xD_g = nullptr;    // float g() - world Y
    static jmethodID mid_xD_getX = nullptr; // float getX()
    static jmethodID mid_xD_getY = nullptr; // float getY()
    static jfieldID fid_xD_a = nullptr;     // xF a - ShipData
    static jfieldID fid_xD_g_field = nullptr; // vD g - WorldScreen reference
    
    static jclass cls_xF = nullptr;
    static jfieldID fid_xF_F = nullptr;     // aA F - player name
    static jfieldID fid_xF_G = nullptr;     // aA G - clan name
    
    static jclass cls_aA = nullptr;
    static jmethodID mid_aA_a = nullptr;    // Object a() - get value
    
    static jclass cls_ArrayList = nullptr;
    static jmethodID mid_ArrayList_size = nullptr;
    static jmethodID mid_ArrayList_get = nullptr;
    
    // jq (Attack Manager) class and methods
    static jclass cls_jq = nullptr;
    static jfieldID fid_vD_i = nullptr;     // static jq i - Attack manager instance
    static jmethodID mid_jq_a = nullptr;    // void a(xD) - Select target
    static jmethodID mid_jq_c = nullptr;    // void c() - Start attack

    static PlayerData g_playerData;
    static std::vector<ShipData> g_allShips;
    static AttackData g_attackData;
    static std::vector<ShipData> g_deadShips;
    static std::unordered_set<int> g_deadShipIds;
    static DWORD g_lastUpdate = 0;
    
    // Cached ship objects for attack (global refs)
    static std::vector<std::pair<int, jobject>> g_cachedShips; // shipId -> global ref

    static bool EnsureEnv(JNIEnv** envOut) {
        if (!g_jvm) return false;
        JNIEnv* env = nullptr;
        if (g_jvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
            if (g_jvm->AttachCurrentThread(reinterpret_cast<void**>(&env), nullptr) != JNI_OK) {
                return false;
            }
        }
        *envOut = env;
        return true;
    }

    static const char* GetFactionName(int factionId) {
        static const char* factions[] = {"Unknown", "Vega", "Solar", "Orion"};
        return (factionId >= 1 && factionId <= 3) ? factions[factionId] : factions[0];
    }

    static std::string ReadStringField(JNIEnv* env, jobject obj, jfieldID fieldId) {
        if (!obj || !fieldId) return "";
        
        jobject aA_obj = env->GetObjectField(obj, fieldId);
        if (!aA_obj) return "";
        
        jobject strObj = env->CallObjectMethod(aA_obj, mid_aA_a);
        if (!strObj || env->ExceptionCheck()) {
            env->ExceptionClear();
            env->DeleteLocalRef(aA_obj);
            return "";
        }
        
        const char* str = env->GetStringUTFChars((jstring)strObj, nullptr);
        std::string result = str ? str : "";
        if (str) env->ReleaseStringUTFChars((jstring)strObj, str);
        
        env->DeleteLocalRef(strObj);
        env->DeleteLocalRef(aA_obj);
        return result;
    }

    static ShipData ReadShipData(JNIEnv* env, jobject ship) {
        ShipData data;
        if (!ship) return data;

        data.shipId = env->CallIntMethod(ship, mid_xD_b);
        if (env->ExceptionCheck()) { env->ExceptionClear(); return data; }

        data.playerId = env->CallIntMethod(ship, mid_xD_c);
        if (env->ExceptionCheck()) { env->ExceptionClear(); }

        data.shipType = env->CallIntMethod(ship, mid_xD_d);
        if (env->ExceptionCheck()) { env->ExceptionClear(); }

        data.factionId = env->CallIntMethod(ship, mid_xD_u);
        if (env->ExceptionCheck()) { env->ExceptionClear(); }

        data.paramE = env->CallIntMethod(ship, mid_xD_e);
        if (env->ExceptionCheck()) { env->ExceptionClear(); }

        data.paramI = env->CallIntMethod(ship, mid_xD_i);
        if (env->ExceptionCheck()) { env->ExceptionClear(); }

        data.isLocalPlayer = env->CallBooleanMethod(ship, mid_xD_A);
        if (env->ExceptionCheck()) { env->ExceptionClear(); }
        
        data.isDead = env->CallBooleanMethod(ship, mid_xD_p);
        if (env->ExceptionCheck()) { env->ExceptionClear(); }
        
        // Faction membership is a proxy for player status.
        data.isPlayer = (data.factionId == 1 || data.factionId == 2 || data.factionId == 3);

        data.worldX = env->CallFloatMethod(ship, mid_xD_f);
        data.worldY = env->CallFloatMethod(ship, mid_xD_g);
        data.screenX = env->CallFloatMethod(ship, mid_xD_getX);
        data.screenY = env->CallFloatMethod(ship, mid_xD_getY);
        
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }

        data.factionName = GetFactionName(data.factionId);

        // The Java name and clan fields live in a nested object.
        jobject xF_obj = env->GetObjectField(ship, fid_xD_a);
        if (xF_obj && !env->ExceptionCheck()) {
            data.playerName = ReadStringField(env, xF_obj, fid_xF_F);
            data.clanName = ReadStringField(env, xF_obj, fid_xF_G);
            env->DeleteLocalRef(xF_obj);
        }
        
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }

        return data;
    }

    static bool CacheJNI(JNIEnv* env) {
        if (!cls_vD) {
            cls_vD = (jclass)env->NewGlobalRef(env->FindClass("vD"));
            if (!cls_vD) {
                LOG("[JNI] Failed to find vD class\n");
                return false;
            }
            fid_vD_b = env->GetStaticFieldID(cls_vD, "b", "LxD;");
            fid_vD_e = env->GetFieldID(cls_vD, "e", "Ljava/util/ArrayList;");
            if (!fid_vD_b || !fid_vD_e) {
                LOG("[JNI] Failed to find vD fields\n");
                return false;
            }
        }
        
        if (!cls_xD) {
            cls_xD = (jclass)env->NewGlobalRef(env->FindClass("xD"));
            if (!cls_xD) {
                LOG("[JNI] Failed to find xD class\n");
                return false;
            }
            
            mid_xD_A = env->GetMethodID(cls_xD, "A", "()Z");
            mid_xD_b = env->GetMethodID(cls_xD, "b", "()I");
            mid_xD_c = env->GetMethodID(cls_xD, "c", "()I");
            mid_xD_d = env->GetMethodID(cls_xD, "d", "()I");
            mid_xD_u = env->GetMethodID(cls_xD, "u", "()I");
            mid_xD_p = env->GetMethodID(cls_xD, "p", "()Z");
            mid_xD_m = env->GetMethodID(cls_xD, "m", "()LxD;");
            mid_xD_e = env->GetMethodID(cls_xD, "e", "()I");
            mid_xD_i = env->GetMethodID(cls_xD, "i", "()I");
            mid_xD_f = env->GetMethodID(cls_xD, "f", "()F");
            mid_xD_g = env->GetMethodID(cls_xD, "g", "()F");
            mid_xD_getX = env->GetMethodID(cls_xD, "getX", "()F");
            mid_xD_getY = env->GetMethodID(cls_xD, "getY", "()F");
            fid_xD_a = env->GetFieldID(cls_xD, "a", "LxF;");
            fid_xD_g_field = env->GetFieldID(cls_xD, "g", "LvD;");
            
            if (!mid_xD_A || !mid_xD_b || !mid_xD_c || !mid_xD_d || !mid_xD_u || !mid_xD_p || !mid_xD_m ||
                !mid_xD_e || !mid_xD_i || !mid_xD_f || !mid_xD_g || !mid_xD_getX || !mid_xD_getY || !fid_xD_a || !fid_xD_g_field) {
                LOG("[JNI] Failed to find xD methods/fields\n");
                return false;
            }
        }
        
        if (!cls_xF) {
            cls_xF = (jclass)env->NewGlobalRef(env->FindClass("xF"));
            if (!cls_xF) {
                LOG("[JNI] Failed to find xF class\n");
                return false;
            }
            
            fid_xF_F = env->GetFieldID(cls_xF, "F", "LaA;");
            fid_xF_G = env->GetFieldID(cls_xF, "G", "LaA;");
            
            if (!fid_xF_F || !fid_xF_G) {
                LOG("[JNI] Failed to find xF fields\n");
                return false;
            }
        }
        
        if (!cls_aA) {
            cls_aA = (jclass)env->NewGlobalRef(env->FindClass("aA"));
            if (!cls_aA) {
                LOG("[JNI] Failed to find aA class\n");
                return false;
            }
            
            mid_aA_a = env->GetMethodID(cls_aA, "a", "()Ljava/lang/Object;");
            
            if (!mid_aA_a) {
                LOG("[JNI] Failed to find aA methods\n");
                return false;
            }
        }

        if (!cls_ArrayList) {
            cls_ArrayList = (jclass)env->NewGlobalRef(env->FindClass("java/util/ArrayList"));
            if (!cls_ArrayList) {
                LOG("[JNI] Failed to find ArrayList class\n");
                return false;
            }
            mid_ArrayList_size = env->GetMethodID(cls_ArrayList, "size", "()I");
            mid_ArrayList_get = env->GetMethodID(cls_ArrayList, "get", "(I)Ljava/lang/Object;");
            if (!mid_ArrayList_size || !mid_ArrayList_get) {
                LOG("[JNI] Failed to find ArrayList methods\n");
                return false;
            }
        }
        
        if (!cls_jq) {
            cls_jq = (jclass)env->NewGlobalRef(env->FindClass("jq"));
            if (!cls_jq) {
                LOG("[JNI] Failed to find jq class\n");
                return false;
            }
            
            fid_vD_i = env->GetStaticFieldID(cls_vD, "i", "Ljq;");
            if (!fid_vD_i) {
                LOG("[JNI] Failed to find vD.i field\n");
                return false;
            }
            
            mid_jq_a = env->GetMethodID(cls_jq, "a", "(LxD;)V");  // void a(xD target)
            mid_jq_c = env->GetMethodID(cls_jq, "c", "()V");      // void c()
            
            if (!mid_jq_a || !mid_jq_c) {
                LOG("[JNI] Failed to find jq methods\n");
                return false;
            }
        }
        
        return !env->ExceptionCheck();
    }

    bool Initialize() {
        JNIEnv* env = nullptr;
        jint count = 0;
        
        if (JNI_GetCreatedJavaVMs(&g_jvm, 1, &count) != JNI_OK || !g_jvm) {
            LOG("[JNI] Failed to get JVM\n");
            g_playerData.status = "JVM Not Found";
            return false;
        }
        
        if (g_jvm->AttachCurrentThread(reinterpret_cast<void**>(&env), nullptr) != JNI_OK) {
            LOG("[JNI] Failed to attach to JVM thread\n");
            g_playerData.status = "Attach Failed";
            return false;
        }
        
        if (!CacheJNI(env)) {
            LOG("[JNI] Failed to cache JNI references\n");
            g_playerData.status = "Cache Failed";
            return false;
        }
        
        g_playerData.status = "Connected";
        return true;
    }

    void Update() {
        DWORD now = GetTickCount();
        if (now - g_lastUpdate < 100) return;
        g_lastUpdate = now;

        JNIEnv* env = nullptr;
        if (!EnsureEnv(&env)) {
            g_playerData.isValid = false;
            g_playerData.status = "JVM Disconnected";
            g_allShips.clear();
            g_attackData.hasTarget = false;
            return;
        }

        jobject localPlayer = env->GetStaticObjectField(cls_vD, fid_vD_b);
        if (!localPlayer) {
            g_playerData.isValid = false;
            g_playerData.status = "Player Not Loaded";
            env->ExceptionClear();
            return;
        }

        g_playerData.ship = ReadShipData(env, localPlayer);
        g_playerData.isValid = true;
        g_playerData.status = "Active";

        jobject target = env->CallObjectMethod(localPlayer, mid_xD_m);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            target = nullptr;
        }

        if (target) {
            g_attackData.hasTarget = true;
            g_attackData.target = ReadShipData(env, target);
            g_attackData.lastAttackTime = now;
            env->DeleteLocalRef(target);
        } else {
            if (now - g_attackData.lastAttackTime > 3000) {
                g_attackData.hasTarget = false;
            }
        }

        jobject vDInstance = env->GetObjectField(localPlayer, fid_xD_g_field);
        if (!vDInstance) {
            env->DeleteLocalRef(localPlayer);
            return;
        }

        jobject shipList = env->GetObjectField(vDInstance, fid_vD_e);
        if (shipList) {
            g_allShips.clear();
            
            // These global references belong to the previous sample.
            for (auto& pair : g_cachedShips) {
                if (pair.second) {
                    env->DeleteGlobalRef(pair.second);
                }
            }
            g_cachedShips.clear();
            
            jint size = env->CallIntMethod(shipList, mid_ArrayList_size);
            if (!env->ExceptionCheck() && size > 0) {
                jint limit = (size < 50) ? size : 50;
                for (jint i = 0; i < limit; i++) {
                    jobject ship = env->CallObjectMethod(shipList, mid_ArrayList_get, i);
                    if (ship) {
                        ShipData shipData = ReadShipData(env, ship);
                        if (shipData.shipId != -1) {
                            g_allShips.push_back(shipData);
                            
                            jobject globalShip = env->NewGlobalRef(ship);
                            if (globalShip) {
                                g_cachedShips.push_back(std::make_pair(shipData.shipId, globalShip));
                            }
                            
                            if (shipData.isDead && g_deadShipIds.find(shipData.shipId) == g_deadShipIds.end()) {
                                shipData.deathTime = now;
                                g_deadShips.push_back(shipData);
                                g_deadShipIds.insert(shipData.shipId);
                                
                                // Removing the ID lets a later sample record it again.
                                if (g_deadShips.size() > 50) {
                                    g_deadShipIds.erase(g_deadShips.front().shipId);
                                    g_deadShips.erase(g_deadShips.begin());
                                }
                            }
                        }
                        env->DeleteLocalRef(ship);
                    }
                }
            }
            env->DeleteLocalRef(shipList);
        }

        env->DeleteLocalRef(vDInstance);
        env->DeleteLocalRef(localPlayer);
    }

    const PlayerData& GetPlayerData() {
        return g_playerData;
    }

    const std::vector<ShipData>& GetAllShips() {
        return g_allShips;
    }

    const AttackData& GetAttackData() {
        return g_attackData;
    }
    
    const std::vector<ShipData>& GetDeadShips() {
        return g_deadShips;
    }
    
    static jobject GetAttackManager(JNIEnv* env) {
        if (!env || !cls_vD || !fid_vD_i) return nullptr;
        jobject jqInstance = env->GetStaticObjectField(cls_vD, fid_vD_i);
        if (!jqInstance) env->ExceptionClear();
        return jqInstance;
    }
    
    bool SelectTarget(jobject targetShip) {
        JNIEnv* env = nullptr;
        if (!EnsureEnv(&env) || !targetShip) {
            return false;
        }
        
        jobject jqInstance = GetAttackManager(env);
        if (!jqInstance) {
            return false;
        }
        
        env->CallVoidMethod(jqInstance, mid_jq_a, targetShip);
        env->DeleteLocalRef(jqInstance);
        
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return false;
        }
        return true;
    }
    
    bool StartAttack() {
        JNIEnv* env = nullptr;
        if (!EnsureEnv(&env)) {
            return false;
        }
        
        jobject jqInstance = GetAttackManager(env);
        if (!jqInstance) {
            return false;
        }
        
        env->CallVoidMethod(jqInstance, mid_jq_c);
        env->DeleteLocalRef(jqInstance);
        
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return false;
        }
        return true;
    }
    
    bool AttackShip(int shipId) {
        JNIEnv* env = nullptr;
        if (!EnsureEnv(&env)) {
            return false;
        }
        
        jobject targetShip = nullptr;
        for (const auto& pair : g_cachedShips) {
            if (pair.first == shipId) {
                targetShip = pair.second;
                break;
            }
        }
        
        if (!targetShip) {
            return false;
        }
        
        return SelectTarget(targetShip) && StartAttack();
    }

    void Shutdown() {
        JNIEnv* env = nullptr;
        if (!EnsureEnv(&env)) {
            g_jvm = nullptr;
            return;
        }
        
        for (auto& pair : g_cachedShips) {
            if (pair.second) {
                env->DeleteGlobalRef(pair.second);
            }
        }
        g_cachedShips.clear();
        g_deadShipIds.clear();
        
        jclass* allClasses[] = {&cls_vD, &cls_xD, &cls_xF, &cls_aA, &cls_ArrayList, &cls_jq};
        for (jclass* cls : allClasses) {
            if (*cls) {
                env->DeleteGlobalRef(*cls);
                *cls = nullptr;
            }
        }
        
        g_jvm = nullptr;
    }
}
