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
#include "Control/entryexits.h"
#include "Control/shopping.h"
#include "Core/Game.h"
#include "Core/Wanted.h"
#include "Buildings/IplStore.h"
#include "Collision/ColStore.h"
#include "Renderer/Streaming.h"
#include "Interiors/InteriorManager.h"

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

static void forceWeather(void)
{
    CWeather::ForceWeather(CWeather::NewWeatherType);
}

static int32_t wantedLevel;
static int32_t maxWantedLevel = 6;

static CEntryExit *aInteriorExits[NUM_ENTRY_EXITS];
static char aInteriorTitles[NUM_ENTRY_EXITS][ENTRYEXIT_TITLE_LENGTH + 1];
static const char *aInteriorNames[NUM_ENTRY_EXITS];
static int32_t numInteriors;
static int32_t interiorIndex;
static DebugMenuEntry *interiorEntry;

static CEntryExit *FindEntryExitMate(CEntryExit *ee)
{
    if (ee->pLink)
        return ee->pLink;
    for (int32_t i = 0; i < NUM_ENTRY_EXITS; i++)
    {
        CEntryExit *other = CEntryExitManager::mp_poolEntryExits->GetSlot(i);
        if (other && other->pLink == ee)
            return other;
    }
    return NULL;
}

static bool IsOutsideWorldEE(CEntryExit *ee)
{
    CVector centre;
    ee->GetCentre(centre);
    return centre.x >= -3100.0f && centre.x <= 3100.0f && centre.y >= -3100.0f && centre.y <= 3100.0f && centre.z >= -20.0f &&
           centre.z <= 300.0f;
}

static void BuildInteriorList(void)
{
    numInteriors = 0;
    for (int32_t i = 0; i < NUM_ENTRY_EXITS; i++)
    {
        CEntryExit *ee = CEntryExitManager::mp_poolEntryExits->GetSlot(i);
        if (!ee || !ee->cTitle[0])
            continue;
        CEntryExit *mate = FindEntryExitMate(ee);
        if (mate && IsOutsideWorldEE(ee) && !IsOutsideWorldEE(mate))
            continue;
        aInteriorExits[numInteriors] = ee;
        memcpy(aInteriorTitles[numInteriors], ee->cTitle, ENTRYEXIT_TITLE_LENGTH);
        aInteriorTitles[numInteriors][ENTRYEXIT_TITLE_LENGTH] = 0;
        numInteriors++;
    }
    for (int32_t i = 1; i < numInteriors; i++)
    {
        CEntryExit *ee = aInteriorExits[i];
        char title[ENTRYEXIT_TITLE_LENGTH + 1];
        memcpy(title, aInteriorTitles[i], sizeof(title));
        int32_t j = i - 1;
        while (j >= 0 && strcmp(aInteriorTitles[j], title) > 0)
        {
            aInteriorExits[j + 1] = aInteriorExits[j];
            memcpy(aInteriorTitles[j + 1], aInteriorTitles[j], sizeof(title));
            j--;
        }
        aInteriorExits[j + 1] = ee;
        memcpy(aInteriorTitles[j + 1], title, sizeof(title));
    }
    for (int32_t i = 0; i < NUM_ENTRY_EXITS; i++)
        aInteriorNames[i] = aInteriorTitles[i];
}

static void EnsureInteriorList(void)
{
    if (numInteriors > 0)
        return;
    BuildInteriorList();
    if (interiorEntry && numInteriors > 0)
    {
        DebugMenuEntrySetUpperBound(interiorEntry, numInteriors - 1);
        if (interiorIndex >= numInteriors)
            interiorIndex = numInteriors - 1;
    }
}

static void TeleportToInterior(void)
{
    EnsureInteriorList();
    if (interiorIndex < 0 || interiorIndex >= numInteriors)
        return;

    CEntryExit *ee = aInteriorExits[interiorIndex];
    CPed *pPed = FindPlayerPed();
    CVehicle *veh = FindPlayerVehicle();
    CVector pos(ee->spawnx, ee->spawny, ee->spawnz);
    bool inVehicle = veh && pPed->m_nPedFlags.bInVehicle;

    if (inVehicle && !((veh->GetVehicleType() == VEHICLE_TYPE_CAR && (ee->flags & EEFLAG_CARS_ALLOWED)) ||
                       (veh->GetVehicleType() == VEHICLE_TYPE_BIKE && (ee->flags & EEFLAG_BIKES_ALLOWED))))
        return;

    CEntryExit *mate = FindEntryExitMate(ee);
    CEntryExit *outsideEE = ee;
    CEntryExit *insideEE = ee;
    if (mate)
    {
        outsideEE = ee->pz >= mate->pz ? ee : mate;
        insideEE = outsideEE == ee ? mate : ee;
        ee->pLink = mate;
        mate->pLink = ee;
    }
    uint8 destArea = ee->areacode;

    CGame::currArea = (eVisibleArea)destArea;
    pPed->SetAreaCode(destArea);
    if (inVehicle)
        veh->SetAreaCode(destArea);

    CColStore::AddCollisionNeededAtPosn(pos);
    CIplStore::AddIplsNeededAtPosn(pos);
    CStreaming::AddModelsToRequestList(pos, STRFLAG_LOADSCENE);
    CRenderer::RequestObjectsInDirection(pos, ee->spawnrot, STRFLAG_LOADSCENE);
    CStreaming::LoadAllRequestedModels(false);
    CRenderer::RequestObjectsInDirection(pos, ee->spawnrot, STRFLAG_LOADSCENE);
    CStreaming::LoadScene(pos);
    CStreaming::LoadAllRequestedModels(false);

    if (inVehicle)
    {
        veh->Teleport(pos, false);
        veh->SetHeading(DEGTORAD(ee->spawnrot));
    }
    else
    {
        CEntryExit::ms_spawnPoint = ee;
        ee->FindValidTeleportPoint(pos);
        pPed->Teleport(pos, false);
        pPed->SetHeading(DEGTORAD(ee->spawnrot));
    }

    CEntryExitManager::SetAreaCodeForVisibleObjects();

    if ((ee->flags & EEFLAG_SHOP) || (mate && (mate->flags & EEFLAG_SHOP)))
    {
        outsideEE->SetFlag(EEFLAG_LEAVE_SHOP);
        if (!inVehicle && ee == insideEE)
            insideEE->SetFlag(EEFLAG_LEAVE_SHOP);
    }
    else
        CShopping::RemoveLoadedShop();

    g_interiorMan.SetEntryExitPtr(mate && ee == insideEE ? ee : outsideEE);

    CEntryExitManager::ClearEntryExitStack();
    if (mate && ee == outsideEE)
    {
        if (destArea != AREA_MAIN_MAP)
            CEntryExitManager::AddEntryExitToStack(ee);
        pPed->m_pLastEntryExit = destArea == AREA_MAIN_MAP ? NULL : insideEE;
    }
    else if (mate)
        pPed->m_pLastEntryExit = NULL;
    else
    {
        pPed->m_pLastEntryExit = destArea == AREA_MAIN_MAP ? NULL : ee;
        if (destArea != AREA_MAIN_MAP)
            CEntryExitManager::AddEntryExitToStack(ee);
    }
}

void DebugMenuLazyInitHook(void)
{
    EnsureInteriorList();

    CWanted *wanted = FindPlayerWanted();
    if (wanted)
        wantedLevel = wanted->GetWantedLevel();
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
    e = DebugMenuAddVar("Time & Weather", "Old Weather", (int16_t *)&CWeather::OldWeatherType, nil, 1, 0, 22, weathers);
    DebugMenuEntrySetWrap(e, true);
    e = DebugMenuAddVar("Time & Weather", "New Weather", (int16_t *)&CWeather::NewWeatherType, forceWeather, 1, 0, 22, weathers);
    DebugMenuEntrySetWrap(e, true);
    DebugMenuAddVar("Time & Weather", "Time scale", &CTimer::ms_fTimeScale, nil, 0.1f, 0.0f, 10.0f);

    DebugMenuAddVar("Player", "Money", &CWorld::Players[0].Score, nil, 1000, -1000000, 100000000, nil);
    DebugMenuAddCmd("Player", "Health (full)", CCheat::HealthCheat);
    DebugMenuAddCmd("Player", "Armour (full)", CCheat::MoneyArmourHealthCheat);
    DebugMenuAddCmd("Player", "Wanted level up", CCheat::WantedLevelUpCheat);
    DebugMenuAddCmd("Player", "Wanted level down", CCheat::WantedLevelDownCheat);
    e = DebugMenuAddVar("Player", "Wanted level", &wantedLevel, nil, 1, 0, 6, nil);
    DebugMenuEntrySetWrap(e, true);
    DebugMenuAddCmd("Player", "Set wanted level", []() {
        CWanted *wanted = FindPlayerWanted();
        if (wanted)
            wanted->SetWantedLevel(wantedLevel);
    });
    e = DebugMenuAddVar("Player", "Max wanted level", &maxWantedLevel, nil, 1, 0, 6, nil);
    DebugMenuEntrySetWrap(e, true);
    DebugMenuAddCmd("Player", "Set max wanted level", []() { CWanted::SetMaximumWantedLevel(maxWantedLevel); });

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
    for (int32_t i = 0; i < NUM_ENTRY_EXITS; i++)
        aInteriorNames[i] = aInteriorTitles[i];
    e = DebugMenuAddVar("Interiors", "Interior", &interiorIndex, nil, 1, 0, NUM_ENTRY_EXITS - 1, aInteriorNames);
    DebugMenuEntrySetWrap(e, true);
    interiorEntry = e;
    DebugMenuAddCmd("Interiors", "Teleport to interior", TeleportToInterior);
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
