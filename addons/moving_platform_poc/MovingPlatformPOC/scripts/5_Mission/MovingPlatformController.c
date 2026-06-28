class MPF_MovingPlatformController
{
    protected const string LOG_PREFIX = "[MPF] ";
    protected const int STATE_SAVE_INTERVAL_MS = 1000;

    protected string m_SystemId;
    protected string m_StateFile;
    protected ref MPF_RouteDefinition m_Route;
    protected MPF_MovingPlatformPart m_Platform;
    protected bool m_Ready;
    protected ref MPF_PlatformSimulation m_Simulation;
    protected MPF_SimulationTrigger m_SimulationTrigger;
    protected int m_LastStateSaveMs;

    void MPF_MovingPlatformController()
    {
    }

    static int MPF_DeleteStaleRuntimeObjectsGlobal()
    {
        array<Object> objects = new array<Object>();
        array<CargoBase> proxyCargos = new array<CargoBase>();
        GetGame().GetObjectsAtPosition("7680 0 7680", 30000.0, objects, proxyCargos);

        int deleted = 0;
        foreach (Object obj : objects)
        {
            if (MPF_MovingPlatformPart.Cast(obj) || MPF_SimulationTrigger.Cast(obj))
            {
                GetGame().ObjectDelete(obj);
                deleted++;
            }
        }

        Print(string.Format("[MPF] Cleanup deleted stale runtime objects=%1", deleted));
        return deleted;
    }

    protected string MPF_BuildStateFile(string systemId)
    {
        return "$profile:MPF_state_" + systemId + ".json";
    }

    protected void MPF_SavePersistentState()
    {
        if (!m_Simulation)
            return;

        MPF_PersistedState state = new MPF_PersistedState();
        m_Simulation.GetPersistedState(state);
        JsonFileLoader<MPF_PersistedState>.JsonSaveFile(m_StateFile, state);
    }

    protected void MPF_LoadPersistentState()
    {
        if (!m_Simulation || !FileExist(m_StateFile))
            return;

        MPF_PersistedState state = new MPF_PersistedState();
        JsonFileLoader<MPF_PersistedState>.JsonLoadFile(m_StateFile, state);

        if (!m_Simulation.ApplyPersistedState(state))
            return;

        Print(string.Format("%1[%2] Loaded persisted state. progress=%3 dir=%4 running=%5 dwelling=%6 dwellRemainingMs=%7",
            LOG_PREFIX,
            m_SystemId,
            state.Progress,
            state.Direction,
            state.Running,
            state.Dwelling,
            state.DwellRemainingMs));
    }

    protected void MPF_CleanupInitFailure()
    {
        if (m_SimulationTrigger)
        {
            GetGame().ObjectDelete(m_SimulationTrigger);
            m_SimulationTrigger = null;
        }

        if (m_Platform)
        {
            GetGame().ObjectDelete(m_Platform);
            m_Platform = null;
        }

        if (m_Simulation)
            m_Simulation.Shutdown();

        m_Simulation = null;
        m_Ready = false;
    }

    void ~MPF_MovingPlatformController()
    {
        MPF_SavePersistentState();

        if (m_SimulationTrigger)
        {
            GetGame().ObjectDelete(m_SimulationTrigger);
            m_SimulationTrigger = null;
        }

        if (m_Platform)
        {
            GetGame().ObjectDelete(m_Platform);
            m_Platform = null;
        }

        if (m_Simulation)
            m_Simulation.Shutdown();

        m_Simulation = null;
    }

    bool Init(MPF_RouteDefinition route)
    {
        if (!route || !route.Points || route.Points.Count() < 2)
            return false;

        m_Route = route;
        m_SystemId = route.Id;
        m_StateFile = MPF_BuildStateFile(m_SystemId);

        vector spawnPos = route.Points[0];

        Print(string.Format("%1[%2] Init called. points=%3 maxSpeed=%4 rampUp=%5 rampDown=%6",
            LOG_PREFIX,
            m_SystemId,
            route.Points.Count(),
            route.MaxSpeedMps,
            route.RampUpMps2,
            route.RampDownMps2));

        m_Platform = MPF_MovingPlatformPart.Cast(GetGame().CreateObjectEx("MPF_MovingPlatformPart", spawnPos, ECE_OBJECT_SWAP, RF_NONE));
        if (!m_Platform)
        {
            Print(string.Format("%1[%2] CreateObjectEx failed for MPF_MovingPlatformPart.", LOG_PREFIX, m_SystemId));
            MPF_CleanupInitFailure();
            return false;
        }

        m_Simulation = new MPF_PlatformSimulation();
        m_Ready = m_Simulation.Init(m_Platform, route);
        if (!m_Ready)
        {
            Print(string.Format("%1[%2] Simulation init failed.", LOG_PREFIX, m_SystemId));
            MPF_CleanupInitFailure();
            return false;
        }

        m_SimulationTrigger = MPF_SimulationTrigger.Cast(GetGame().CreateObjectEx("MPF_SimulationTrigger", "1000 -100 1000", ECE_OBJECT_SWAP, RF_NONE));
        if (!m_SimulationTrigger)
        {
            Print(string.Format("%1[%2] CreateObjectEx failed for MPF_SimulationTrigger.", LOG_PREFIX, m_SystemId));
            MPF_CleanupInitFailure();
            return false;
        }

        m_SimulationTrigger.MPF_SetSimulation(m_Simulation);

        MPF_LoadPersistentState();
        m_LastStateSaveMs = GetGame().GetTime();

        Print(string.Format("%1[%2] Init complete. ready=%3 entity=%4", LOG_PREFIX, m_SystemId, m_Ready, m_Platform));
        return m_Ready;
    }

    void Start()
    {
        if (m_Simulation)
            m_Simulation.Start();
    }

    void Stop()
    {
        if (m_Simulation)
            m_Simulation.Stop();
    }

    bool IsRunning()
    {
        return m_Simulation && m_Simulation.IsRunning();
    }

    void OnUpdate(float dt)
    {
        if (!m_Ready || !m_Platform)
            return;

        if (m_SimulationTrigger)
            m_SimulationTrigger.OnUpdate(dt);

        int now = GetGame().GetTime();
        if ((now - m_LastStateSaveMs) >= STATE_SAVE_INTERVAL_MS)
        {
            MPF_SavePersistentState();
            m_LastStateSaveMs = now;
        }
    }
}

modded class MissionServer
{
    protected ref array<ref MPF_MovingPlatformController> m_MPF_Controllers;
    protected ref array<ref MPF_RouteDefinition> m_MPF_Routes;
    protected bool m_MPF_InitDone;
    protected int m_MPF_InitAtMs;

    protected const int MPF_INIT_DELAY_MS = 60000;

    void ~MissionServer()
    {
        m_MPF_Controllers = null;
        m_MPF_Routes = null;
    }

    protected void MPF_BuildRoutes()
    {
        m_MPF_Routes = new array<ref MPF_RouteDefinition>();

        MPF_RouteDefinition gondolaMain = new MPF_RouteDefinition();
        gondolaMain.Id = "gondola_main";
        gondolaMain.MaxSpeedMps = 0.65;
        gondolaMain.RampUpMps2 = 0.25;
        gondolaMain.RampDownMps2 = 0.35;
        gondolaMain.TurnRateDegPerSec = 45.0;
        gondolaMain.DwellDurationMs = 20000;
        gondolaMain.Points.Insert("4233 337.8 10573");   // Start
        gondolaMain.Points.Insert("4236.2 337.8 10570.4"); // Polygon point 1
        gondolaMain.Points.Insert("4239.7 337.8 10567.4"); // Polygon point 2
        gondolaMain.Points.Insert("4238.6 337.8 10564.7"); // End
        m_MPF_Routes.Insert(gondolaMain);

        MPF_RouteDefinition gondolaExamplePoly = new MPF_RouteDefinition();
        gondolaExamplePoly.Id = "gondola_example_poly";
        gondolaExamplePoly.MaxSpeedMps = 0.55;
        gondolaExamplePoly.RampUpMps2 = 0.20;
        gondolaExamplePoly.RampDownMps2 = 0.30;
        gondolaExamplePoly.TurnRateDegPerSec = 35.0;
        gondolaExamplePoly.DwellDurationMs = 15000;
        gondolaExamplePoly.Points.Insert("4250 337.8 10580");   // Start
        gondolaExamplePoly.Points.Insert("4254.2 337.8 10576.8"); // Polygon point 1
        gondolaExamplePoly.Points.Insert("4259.4 337.8 10578.6"); // Polygon point 2
        gondolaExamplePoly.Points.Insert("4262.1 337.8 10572.8"); // Polygon point 3
        gondolaExamplePoly.Points.Insert("4258.4 337.8 10568.1"); // End
        m_MPF_Routes.Insert(gondolaExamplePoly);
    }

    override void OnInit()
    {
        super.OnInit();

        Print("[MPF] MissionServer.OnInit reached.");

        m_MPF_Controllers = new array<ref MPF_MovingPlatformController>();
        MPF_BuildRoutes();

        m_MPF_InitDone = false;
        m_MPF_InitAtMs = GetGame().GetTime() + MPF_INIT_DELAY_MS;

        Print(string.Format("[MPF] Delaying platform init by %1 ms to allow persistence restore. routes=%2", MPF_INIT_DELAY_MS, m_MPF_Routes.Count()));
    }

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);

        if (!m_MPF_InitDone && GetGame().GetTime() >= m_MPF_InitAtMs)
        {
            m_MPF_InitDone = true;

            MPF_MovingPlatformController.MPF_DeleteStaleRuntimeObjectsGlobal();

            foreach (MPF_RouteDefinition route : m_MPF_Routes)
            {
                MPF_MovingPlatformController controller = new MPF_MovingPlatformController();
                if (!controller.Init(route))
                {
                    Print(string.Format("[MPF] Failed to initialize route id=%1", route.Id));
                }
                else
                {
                    m_MPF_Controllers.Insert(controller);
                    Print(string.Format("[MPF] Route initialized id=%1", route.Id));
                }
            }
        }

        foreach (MPF_MovingPlatformController runningController : m_MPF_Controllers)
        {
            if (runningController)
                runningController.OnUpdate(timeslice);
        }
    }
}
