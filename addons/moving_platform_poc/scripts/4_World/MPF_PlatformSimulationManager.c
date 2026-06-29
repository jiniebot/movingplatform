class MPF_PlatformRuntime
{
    protected const string LOG_PREFIX = "[MPF] ";

    protected int m_RouteIndex = -1;
    protected string m_SystemId;
    protected ref MPF_RouteDefinition m_Route;
    protected MPF_MovingPlatformPart m_Platform;
    protected ref MPF_PlatformSimulation m_Simulation;

    void ~MPF_PlatformRuntime()
    {
        Shutdown();
    }

    bool Init(MPF_MovingPlatformPart platform, int routeIndex, MPF_RouteDefinition route)
    {
        if (!platform || routeIndex < 0 || !route || !route.Points || route.Points.Count() < 2)
            return false;

        m_Platform = platform;
        m_RouteIndex = routeIndex;
        m_Route = route;
        m_SystemId = route.Id;
        m_Simulation = new MPF_PlatformSimulation();
        if (!m_Simulation.Init(m_Platform, route))
        {
            Print(string.Format("%1[%2] Runtime init failed.", LOG_PREFIX, m_SystemId));
            Shutdown();
            return false;
        }

        if (m_Platform.MPF_HasStoredPersistedState())
        {
            MPF_PersistedState state = new MPF_PersistedState();
            m_Platform.MPF_BuildPersistedState(state);
            m_Simulation.ApplyPersistedState(state);
        }

        Print(string.Format("%1[%2] Runtime init complete. entity=%3", LOG_PREFIX, m_SystemId, m_Platform));
        return true;
    }

    void Shutdown()
    {
        if (m_Simulation)
            m_Simulation.Shutdown();

        m_Simulation = null;
        m_Platform = null;
        m_Route = null;
        m_SystemId = string.Empty;
        m_RouteIndex = -1;
    }

    int GetRouteIndex()
    {
        return m_RouteIndex;
    }

    MPF_MovingPlatformPart GetPlatform()
    {
        return m_Platform;
    }

    bool MatchesPlatform(MPF_MovingPlatformPart platform)
    {
        return m_Platform && platform && m_Platform == platform;
    }

    void SimulatePhase1(float dt)
    {
        if (!m_Simulation || !m_Platform)
            return;

        m_Simulation.SimulatePhase1(dt);
    }

    void SimulatePhase2(float dt)
    {
        if (!m_Simulation || !m_Platform)
            return;

        m_Simulation.SimulatePhase2(dt);
    }
}

class MPF_PlatformSimulationManager
{
    static ref MPF_PlatformSimulationManager s_Instance;
    protected static int s_PendingSpawnRouteIndex = -1;

    protected const string LOG_PREFIX = "[MPF] ";

    protected ref array<ref MPF_PlatformRuntime> m_Runtimes;
    protected ref array<ref MPF_RouteDefinition> m_Routes;
    protected ref array<int> m_PendingSpawnRouteIndices;
    protected bool m_RoutesEnsured;

    void MPF_PlatformSimulationManager()
    {
        m_Runtimes = new array<ref MPF_PlatformRuntime>();
        m_PendingSpawnRouteIndices = new array<int>();
        m_Routes = MPF_RouteRegistry.MPF_GetRoutes();
        if (!m_Routes)
            m_Routes = new array<ref MPF_RouteDefinition>();
    }

    static int MPF_GetPendingSpawnRouteIndex()
    {
        return s_PendingSpawnRouteIndex;
    }

    protected MPF_PlatformRuntime FindRuntimeByRouteIndex(int routeIndex)
    {
        foreach (MPF_PlatformRuntime runtime : m_Runtimes)
        {
            if (runtime && runtime.GetRouteIndex() == routeIndex)
                return runtime;
        }

        return null;
    }

    protected MPF_PlatformRuntime FindRuntimeByPlatform(MPF_MovingPlatformPart platform)
    {
        foreach (MPF_PlatformRuntime runtime : m_Runtimes)
        {
            if (runtime && runtime.MatchesPlatform(platform))
                return runtime;
        }

        return null;
    }

    protected bool IsRoutePendingSpawn(int routeIndex)
    {
        return m_PendingSpawnRouteIndices.Find(routeIndex) > -1;
    }

    protected void AddPendingSpawnRoute(int routeIndex)
    {
        if (!IsRoutePendingSpawn(routeIndex))
            m_PendingSpawnRouteIndices.Insert(routeIndex);
    }

    protected void RemovePendingSpawnRoute(int routeIndex)
    {
        int idx = m_PendingSpawnRouteIndices.Find(routeIndex);
        if (idx > -1)
            m_PendingSpawnRouteIndices.RemoveOrdered(idx);
    }

    protected void SpawnMissingRoutePlatform(int routeIndex, MPF_RouteDefinition route)
    {
        if (!route || !route.Points || route.Points.Count() < 2 || IsRoutePendingSpawn(routeIndex))
            return;

        vector spawnPos = route.Points[0];
        AddPendingSpawnRoute(routeIndex);
        s_PendingSpawnRouteIndex = routeIndex;
        MPF_MovingPlatformPart platform = MPF_MovingPlatformPart.Cast(GetGame().CreateObjectEx("MPF_MovingPlatformPart", spawnPos, ECE_OBJECT_SWAP, RF_NONE));
        s_PendingSpawnRouteIndex = -1;
        if (!platform)
        {
            RemovePendingSpawnRoute(routeIndex);
            Print(string.Format("%1[%2] CreateObjectEx failed for MPF_MovingPlatformPart.", LOG_PREFIX, route.Id));
        }
    }

    void EnsureRoutePlatforms()
    {
        if (m_RoutesEnsured)
            return;

        bool hasUnresolvedRoute = false;

        for (int routeIndex = 0; routeIndex < m_Routes.Count(); routeIndex++)
        {
            MPF_RouteDefinition route = m_Routes[routeIndex];
            if (!route)
                continue;

            if (!FindRuntimeByRouteIndex(routeIndex))
            {
                hasUnresolvedRoute = true;
                if (!IsRoutePendingSpawn(routeIndex))
                    SpawnMissingRoutePlatform(routeIndex, route);
            }
        }

        if (!hasUnresolvedRoute)
            m_RoutesEnsured = true;
    }

    bool RegisterPlatform(MPF_MovingPlatformPart platform)
    {
        if (!GetGame() || !GetGame().IsServer() || !platform)
            return false;

        int routeIndex = platform.MPF_GetRouteIndex();
        if (routeIndex < 0)
        {
            int pendingRouteIndex = MPF_GetPendingSpawnRouteIndex();
            if (pendingRouteIndex >= 0)
            {
                platform.MPF_SetRouteIndex(pendingRouteIndex);
                routeIndex = pendingRouteIndex;
            }
        }

        if (routeIndex < 0)
        {
            Print(string.Format("%1RegisterPlatform ignored for %2 due to invalid route index.", LOG_PREFIX, platform));
            return false;
        }

        MPF_PlatformRuntime existingForPlatform = FindRuntimeByPlatform(platform);
        if (existingForPlatform)
            return true;

        MPF_PlatformRuntime existingForRoute = FindRuntimeByRouteIndex(routeIndex);
        if (existingForRoute)
        {
            Print(string.Format("%1Duplicate platform for route index=%2 existing=%3 duplicate=%4", LOG_PREFIX, routeIndex, existingForRoute.GetPlatform(), platform));
            GetGame().ObjectDelete(platform);
            return false;
        }

        MPF_RouteDefinition route = MPF_RouteRegistry.MPF_GetRouteByIndex(routeIndex);
        if (!route)
        {
            Print(string.Format("%1RegisterPlatform failed. Missing route for index=%2 entity=%3", LOG_PREFIX, routeIndex, platform));
            return false;
        }

        MPF_PlatformRuntime runtime = new MPF_PlatformRuntime();
        if (!runtime.Init(platform, routeIndex, route))
            return false;

        m_Runtimes.Insert(runtime);
        RemovePendingSpawnRoute(routeIndex);
        return true;
    }

    void UnregisterPlatform(MPF_MovingPlatformPart platform)
    {
        if (!platform || !m_Runtimes)
            return;

        for (int i = m_Runtimes.Count() - 1; i >= 0; i--)
        {
            MPF_PlatformRuntime runtime = m_Runtimes[i];
            if (!runtime || !runtime.MatchesPlatform(platform))
                continue;

            runtime.Shutdown();
            m_Runtimes.RemoveOrdered(i);
            m_RoutesEnsured = false;
            break;
        }
    }

    void SimulatePhase1(float dt)
    {
        EnsureRoutePlatforms();

        foreach (MPF_PlatformRuntime runtime : m_Runtimes)
        {
            if (runtime)
                runtime.SimulatePhase1(dt);
        }
    }

    void SimulatePhase2(float dt)
    {
        foreach (MPF_PlatformRuntime runtime : m_Runtimes)
        {
            if (runtime)
                runtime.SimulatePhase2(dt);
        }
    }
}
