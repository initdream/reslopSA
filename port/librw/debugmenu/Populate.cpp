#include <rwcore.h>
#include <rpworld.h>
#include "debugmenu.h"
#include "Core/Clock.h"
#include "Core/Timer.h"
#include "Core/World.h"
#include "Core/player.h"
#include "Renderer/weather.h"
#include "Renderer/Draw.h"
#include "Control/cheat.h"
#include "Core/ModelIds.h"
#include "Vehicles/Vehicle.h"
#include "Vehicles/Automobile.h"
#include "Vehicles/Bike.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "FrontEnd/Radar.h"
#include "Control/script.h"
#include "Control/gamelogic.h"
#include "Core/FileMgr.h"
#include "FrontEnd/Frontend.h"
#include "Core/Renderer.h"
#include "Peds/PlayerPed.h"
#include "MissionNames.h"

static DebugMenuEntry *carCol1;
static DebugMenuEntry *carCol2;
static int32_t spawnCarId = MODEL_INFERNUS;
static uint8_t dummyColour;

static void SpawnCar(int32_t modelId)
{
    CVehicle *veh = CCheat::VehicleCheat(modelId);
    if (veh)
    {
        DebugMenuEntrySetAddress(carCol1, &veh->m_colour1);
        DebugMenuEntrySetAddress(carCol2, &veh->m_colour2);
    }
}

static void TeleportPlayerTo(CVector pos)
{
    pos.z = CWorld::FindGroundZForCoord(pos.x, pos.y) + 1.0f;
    if (FindPlayerVehicle())
        FindPlayerVehicle()->Teleport(pos, false);
    else
        FindPlayerPed()->Teleport(pos, false);
}

static void TeleportToWaypoint(void)
{
    for (int32_t i = 0; i < NUM_RADAR_TRACES; i++)
    {
        if (CRadar::ms_RadarTrace[i].nBlipSprite == RADAR_SPRITE_WAYPOINT)
        {
            TeleportPlayerTo(CRadar::ms_RadarTrace[i].position);
            break;
        }
    }
}

static int32_t missionIndex;

static void LaunchMissionScript(void)
{
    if (missionIndex < 0 || missionIndex >= CTheScripts::NumberOfMissionScripts)
        return;

    if (CTheScripts::bAlreadyRunningAMissionScript)
        return;

    CTimer::Suspend();

    Int32 seekPosition = CTheScripts::MultiScriptArray[missionIndex].StartOfScriptIndex;

    s_native id = CFileMgr::OpenFile("data\\script\\main.scm", "rb");
    if (id > 0)
    {
        CFileMgr::Seek(id, seekPosition, 0);
        CFileMgr::Read(id, (char *)&CTheScripts::ScriptSpace[SIZE_MAIN_SCRIPT], SIZE_MISSION_SCRIPT);
        CFileMgr::CloseFile(id);

        CTheScripts::WipeLocalVariableMemoryForMissionScript();
        CRunningScript *pNewOne = CTheScripts::StartNewScript(&CTheScripts::ScriptSpace[SIZE_MAIN_SCRIPT]);

        if (pNewOne)
        {
            pNewOne->IsThisAMissionScript = TRUE;
            pNewOne->ThisMustBeTheOnlyMissionRunning = TRUE;
            pNewOne->BaseAddressOfThisScript = &CTheScripts::ScriptSpace[SIZE_MAIN_SCRIPT];

            CTheScripts::bAlreadyRunningAMissionScript = TRUE;

            CGameLogic::ClearSkip(false);
        }
    }

    CTimer::Resume();
}

static void FixCar(void)
{
    CVehicle *veh = FindPlayerVehicle();
    if (!veh)
        return;
    veh->m_nHealth = 1000.0f;
    veh->Fix();
}

static void PlaceOnRoad(void)
{
    CVehicle *veh = FindPlayerVehicle();
    if (!veh)
        return;
    if (veh->GetVehicleType() == VEHICLE_TYPE_CAR)
        ((CAutomobile *)veh)->PlaceOnRoadProperly();
    else if (veh->GetVehicleType() == VEHICLE_TYPE_BIKE)
        ((CBike *)veh)->PlaceOnRoadProperly();
}

static void SwitchCarCollision(void)
{
    CVehicle *veh = FindPlayerVehicle();
    if (veh)
        veh->m_nFlags.bUsesCollision = !veh->m_nFlags.bUsesCollision;
}

static void ToggleComedy(void)
{
    CVehicle *veh = FindPlayerVehicle();
    if (veh)
        veh->m_nVehicleFlags.bComedyControls = !veh->m_nVehicleFlags.bComedyControls;
}

static void switchWeather(void)
{
    CWeather::ForceWeatherNow((eWeatherType)CWeather::NewWeatherType);
}

void DebugMenuPopulate(void)
{
    static const char *weathers[] = {
        "Extrasunny LA", "Sunny LA", "Extrasunny smog LA", "Sunny smog LA", "Cloudy LA",
        "Sunny SF", "Extrasunny SF", "Cloudy SF", "Rainy SF", "Foggy SF",
        "Sunny Vegas", "Extrasunny Vegas", "Cloudy Vegas", "Extrasunny countryside",
        "Sunny countryside", "Cloudy countryside", "Rainy countryside",
        "Extrasunny desert", "Sunny desert", "Sandstorm desert", "Underwater",
        "Extracolours 1", "Extracolours 2",
    };

    DebugMenuEntry *e = DebugMenuAddVar("Time & Weather", "Current Hour", &CClock::ms_nGameClockHours, nil, 1, 0, 23, nil);
    DebugMenuEntrySetWrap(e, true);
    e = DebugMenuAddVar("Time & Weather", "Current Minute", &CClock::ms_nGameClockMinutes, nil, 1, 0, 59, nil);
    DebugMenuEntrySetWrap(e, true);
    e = DebugMenuAddVar("Time & Weather", "Old Weather", (int16_t *)&CWeather::OldWeatherType, switchWeather, 1, 0, 22, weathers);
    DebugMenuEntrySetWrap(e, true);
    e = DebugMenuAddVar("Time & Weather", "New Weather", (int16_t *)&CWeather::NewWeatherType, switchWeather, 1, 0, 22, weathers);
    DebugMenuEntrySetWrap(e, true);
    DebugMenuAddVar("Time & Weather", "Time scale", &CTimer::ms_fTimeScale, nil, 0.1f, 0.0f, 10.0f);

    DebugMenuAddVar("Player", "Money", &CWorld::Players[0].Score, nil, 1000, -1000000, 100000000, nil);
    DebugMenuAddCmd("Player", "Health (full)", CCheat::HealthCheat);
    DebugMenuAddCmd("Player", "Armour (full)", CCheat::MoneyArmourHealthCheat);
    DebugMenuAddCmd("Player", "Wanted level up", CCheat::WantedLevelUpCheat);
    DebugMenuAddCmd("Player", "Wanted level down", CCheat::WantedLevelDownCheat);

    DebugMenuAddCmd("Cheats", "Weapon set 1", CCheat::WeaponCheat1);
    DebugMenuAddCmd("Cheats", "Weapon set 2", CCheat::WeaponCheat2);
    DebugMenuAddCmd("Cheats", "Weapon set 3", CCheat::WeaponCheat3);
    DebugMenuAddCmd("Cheats", "Money, armour, health", CCheat::MoneyArmourHealthCheat);
    DebugMenuAddCmd("Cheats", "Blow up cars", CCheat::BlowUpCarsCheat);
    DebugMenuAddCmd("Cheats", "Mayhem", CCheat::MayhemCheat);
    DebugMenuAddCmd("Cheats", "Everybody attacks player", CCheat::EverybodyAttacksPlayerCheat);
    DebugMenuAddCmd("Cheats", "Tank", CCheat::TankCheat);
    DebugMenuAddCmd("Cheats", "Fast time", CCheat::FastTimeCheat);
    DebugMenuAddCmd("Cheats", "Slow time", CCheat::SlowTimeCheat);
    DebugMenuAddCmd("Cheats", "Sunny weather", CCheat::SunnyWeatherCheat);
    DebugMenuAddCmd("Cheats", "Cloudy weather", CCheat::CloudyWeatherCheat);
    DebugMenuAddCmd("Cheats", "Rainy weather", CCheat::RainyWeatherCheat);
    DebugMenuAddCmd("Cheats", "Foggy weather", CCheat::FoggyWeatherCheat);

    DebugMenuAddCmd("Game", "Teleport to map waypoint", TeleportToWaypoint);
    e = DebugMenuAddVar("Game", "Mission", &missionIndex, nil, 1, 0, (int32_t)(sizeof(aMissionNames) / sizeof(aMissionNames[0])) - 1, aMissionNames);
    DebugMenuEntrySetWrap(e, true);
    DebugMenuAddCmd("Game", "Launch mission", LaunchMissionScript);
    DebugMenuAddCmd("Game", "Fix Car", FixCar);
    DebugMenuAddCmd("Game", "Place Car on Road", PlaceOnRoad);
    DebugMenuAddCmd("Game", "Switch car collision", SwitchCarCollision);
    DebugMenuAddCmd("Game", "Toggle Comedy Controls", ToggleComedy);

    DebugMenuAddVar("Spawn", "Spawn Car ID", &spawnCarId, nil, 1, 400, 610, nil);
    DebugMenuAddCmd("Spawn", "Spawn Car", []() { SpawnCar(spawnCarId); });
    carCol1 = DebugMenuAddVar("Spawn", "First colour", &dummyColour, nil, 1, 0, 255, nil);
    carCol2 = DebugMenuAddVar("Spawn", "Second colour", &dummyColour, nil, 1, 0, 255, nil);
    DebugMenuAddCmd("Spawn", "Spawn Infernus", []() { SpawnCar(MODEL_INFERNUS); });
    DebugMenuAddCmd("Spawn", "Spawn Banshee", []() { SpawnCar(MODEL_BANSHEE); });
    DebugMenuAddCmd("Spawn", "Spawn Comet", []() { SpawnCar(MODEL_COMET); });
    DebugMenuAddCmd("Spawn", "Spawn Cheetah", []() { SpawnCar(MODEL_CHEETAH); });
    DebugMenuAddCmd("Spawn", "Spawn Turismo", []() { SpawnCar(MODEL_TURISMO); });
    DebugMenuAddCmd("Spawn", "Spawn Rhino", []() { SpawnCar(MODEL_RHINO); });
    DebugMenuAddCmd("Spawn", "Spawn Hunter", []() { SpawnCar(MODEL_HUNTER); });
    DebugMenuAddCmd("Spawn", "Spawn Firetruck", []() { SpawnCar(MODEL_FIRETRUK); });
    DebugMenuAddCmd("Spawn", "Spawn Police", []() { SpawnCar(MODEL_COPCARLA); });
    DebugMenuAddCmd("Spawn", "Spawn Taxi", []() { SpawnCar(MODEL_TAXI); });
    DebugMenuAddCmd("Spawn", "Spawn PCJ-600", []() { SpawnCar(MODEL_PCJ600); });
    DebugMenuAddCmd("Spawn", "Spawn Freeway", []() { SpawnCar(MODEL_FREEWAY); });
    DebugMenuAddCmd("Spawn", "Spawn Monster", []() { SpawnCar(MODEL_MONSTER); });
    DebugMenuAddCmd("Spawn", "Spawn Bandito", []() { SpawnCar(MODEL_BANDITO); });
    DebugMenuAddCmd("Spawn", "Spawn Stretch", []() { SpawnCar(MODEL_STRETCH); });

    DebugMenuAddVar("Render", "Brightness", &FrontEndMenuManager.m_field3c, nil, 16, 0, 1024, nil);
    DebugMenuAddVarBool8("Render", "Frame limiter", (bool *)&FrontEndMenuManager.m_PrefsFrameLimiter, nil);
    DebugMenuAddVarBool8("Render", "Wide screen", (bool *)&FrontEndMenuManager.m_PrefsUseWideScreen, nil);
    DebugMenuAddVar("Render", "LOD distance", &FrontEndMenuManager.m_PrefsLOD, nil, 0.1f, 0.0f, 4.0f);

    DebugMenuAddVarBool8("Debug Render", "Roads", &gbRenderRoads, nil);
    DebugMenuAddVarBool8("Debug Render", "Everything but roads", &gbRenderEverythingBarRoads, nil);
    DebugMenuAddVarBool8("Debug Render", "Fading in underwater", &gbRenderFadingInUnderwaterEntities, nil);
    DebugMenuAddVarBool8("Debug Render", "Fading in", &gbRenderFadingInEntities, nil);
    DebugMenuAddVarBool8("Debug Render", "Water", &gbRenderWater, nil);
}
