class MPF_SimulationTrigger : ScriptedEntity
{
    protected MPF_PlatformSimulation m_Simulation;
    protected float m_SimulationRate;
    protected float m_Accumulator;
    protected bool m_DoPostSim;

    void MPF_SetSimulation(MPF_PlatformSimulation simulation)
    {
        m_Simulation = simulation;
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
        if (!m_Simulation)
            return;

        m_Accumulator += dt;
        if (m_Accumulator >= m_SimulationRate)
        {
            m_DoPostSim = true;
            m_Simulation.SimulatePhase1(m_Accumulator);
        }
    }

    override void EOnPostSimulate(IEntity other, float timeSlice)
    {
        if (!m_Simulation || !m_DoPostSim)
            return;

        m_DoPostSim = false;
        m_Simulation.SimulatePhase2(m_Accumulator);
        m_Accumulator = 0.0;
    }

    void OnUpdate(float timeSlice)
    {
        EOnSimulate(null, timeSlice);
        EOnPostSimulate(null, timeSlice);
    }
}
