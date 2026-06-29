class MPF_SimulationTrigger : ScriptedEntity
{
    protected MPF_PlatformSimulationManager m_SimulationManager;
    protected float m_SimulationRate;
    protected float m_Accumulator;
    protected bool m_DoPostSim;

    void MPF_SetSimulationManager(MPF_PlatformSimulationManager simulationManager)
    {
        m_SimulationManager = simulationManager;
    }

    void MPF_SimulationTrigger()
    {
        m_Accumulator = 0.0;
        m_DoPostSim = false;

        PhysicsGeomDef geoms[] = {PhysicsGeomDef("", dGeomCreateBox("1 1 1"), "material/default", 0xffffffff)};
        dBodyCreateGhostEx(this, geoms);

        if (GetGame().IsMultiplayer())
        {
            m_SimulationRate = 0.1; // 10Hz, matches HypeTrain
            SetEventMask(EntityEvent.SIMULATE | EntityEvent.POSTSIMULATE);
        }
        else
        {
            m_SimulationRate = 0.01666;
        }
    }

    override void EOnSimulate(IEntity other, float dt)
    {
        if (!m_SimulationManager)
            return;

        m_Accumulator += dt;
        if (m_Accumulator >= m_SimulationRate)
        {
            m_DoPostSim = true;
            m_SimulationManager.SimulatePhase1(m_Accumulator);
        }
    }

    override void EOnPostSimulate(IEntity other, float timeSlice)
    {
        if (!m_SimulationManager || !m_DoPostSim)
            return;

        m_DoPostSim = false;
        m_SimulationManager.SimulatePhase2(m_Accumulator);
        m_Accumulator = 0.0;
    }

    void OnUpdate(float timeSlice)
    {
        EOnSimulate(null, timeSlice);
        EOnPostSimulate(null, timeSlice);
    }
}
