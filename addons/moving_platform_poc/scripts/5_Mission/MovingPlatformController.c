modded class MissionBase
{
    protected MPF_SimulationTrigger m_MPF_SimulationTrigger;

    void MissionBase()
    {
        if (!GetGame() || !GetGame().IsServer())
            return;

        MPF_PlatformSimulationManager.s_Instance = new MPF_PlatformSimulationManager();
        m_MPF_SimulationTrigger = MPF_SimulationTrigger.Cast(GetGame().CreateObjectEx("MPF_SimulationTrigger", "1000 -100 1000", ECE_OBJECT_SWAP, RF_NONE));

        if (m_MPF_SimulationTrigger)
            m_MPF_SimulationTrigger.MPF_SetSimulationManager(MPF_PlatformSimulationManager.s_Instance);
    }

    void ~MissionBase()
    {
        if (m_MPF_SimulationTrigger)
        {
            GetGame().ObjectDelete(m_MPF_SimulationTrigger);
            m_MPF_SimulationTrigger = null;
        }

        MPF_PlatformSimulationManager.s_Instance = null;
    }

    override void OnInit()
    {
        super.OnInit();
    }

    override void OnUpdate(float timeslice)
    {
        super.OnUpdate(timeslice);

        if (m_MPF_SimulationTrigger)
            m_MPF_SimulationTrigger.OnUpdate(timeslice);
    }
}
