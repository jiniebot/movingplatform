modded class HandActionThrow
{
    override void Action(HandEventBase e)
    {
        super.Action(e);

        HandEventThrow throwEvent = HandEventThrow.Cast(e);
        if (!throwEvent || !throwEvent.m_Player)
            return;

        vector playerVelocity;
        GetGame().GetMission().MissionScript.CallFunction(throwEvent.m_Player, "MPF_GetInheritedVelocity", playerVelocity, null);

        EntityAI item = throwEvent.GetSrcEntity();
        if (item)
            SetVelocity(item, GetVelocity(item) + playerVelocity);
    }
}
