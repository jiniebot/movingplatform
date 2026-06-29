modded class PlayerBase
{
    protected const string MPF_PLAYER_LOG_PREFIX = "[MPF-PLAYER] ";
    protected vector m_MPF_DebugLastPos;
    protected vector m_MPF_DebugLastOri;
    protected int m_MPF_DebugNextLogMs;

    void PlayerBase()
    {
        if (GetGame() && (GetGame().IsClient() || !GetGame().IsMultiplayer()))
        {
            SetEventMask(EntityEvent.SIMULATE);
            m_MPF_DebugLastPos = GetPosition();
            m_MPF_DebugLastOri = GetOrientation();
            m_MPF_DebugNextLogMs = GetGame().GetTime() + 1000;
        }
    }

    protected void MPF_DebugScreen(string message)
    {
        Mission mission = null;
        if (GetGame())
            mission = GetGame().GetMission();

        if (mission)
            mission.OnEvent(ChatMessageEventTypeID, new ChatMessageEventParams(CCDirect, "", message, ""));
    }

    vector MPF_GetInheritedVelocity()
    {
        vector additionalVelocity = vector.Zero;

        MPF_MovingPlatformPart platformParent = MPF_MovingPlatformPart.Cast(GetParent());
        if (platformParent)
            additionalVelocity = platformParent.MPF_GetPathDirection() * platformParent.MPF_GetVelocityF();

        return GetVelocity(this) + additionalVelocity;
    }

    override void PlacingStartLocal(ItemBase item)
    {
        ItemBase.s_MPF_SkipLocationChangeLinkFlag = true;
        super.PlacingStartLocal(item);
        ItemBase.s_MPF_SkipLocationChangeLinkFlag = false;

        if (!MPF_MovingPlatformPart.Cast(GetParent()))
            return;

        Hologram hologram = GetHologramLocal();
        if (!hologram || hologram.GetParentEntity() != item)
            return;

        EntityAI projection = hologram.GetProjectionEntity();
        if (!projection)
            return;

        vector tmParent[4];
        GetTransform(tmParent);

        vector tmProjection[4];
        projection.GetTransform(tmProjection);

        vector tmLocal[4];
        Math3D.MatrixInvMultiply4(tmParent, tmProjection, tmLocal);
        projection.SetTransform(tmLocal);
        AddChild(projection, -1, false);
        projection.Update();
    }

    override void EOnSimulate(IEntity other, float dt)
    {
        super.EOnSimulate(other, dt);

        if (!GetGame() || (!GetGame().IsClient() && GetGame().IsMultiplayer()))
            return;

        if (GetGame().GetPlayer() != this)
            return;

        MPF_MovingPlatformPart platformParent = MPF_MovingPlatformPart.Cast(GetParent());
        string supportType = "none";
        if (platformParent)
        {
            supportType = "parented";
        }
        else
        {
            vector start = GetPosition() + "0 0.2 0";
            vector end = GetPosition() - "0 1.5 0";
            vector contactPos;
            vector contactDir;
            int contactComponent;
            set<Object> objects = new set<Object>();
            if (DayZPhysics.RaycastRV(start, end, contactPos, contactDir, contactComponent, objects, NULL, this, false, false, ObjIntersectGeom, 0.2, CollisionFlags.ALLOBJECTS))
            {
                foreach (Object object : objects)
                {
                    Object root = object;
                    Object parent = Object.Cast(root.GetParent());
                    while (parent)
                    {
                        root = parent;
                        parent = Object.Cast(root.GetParent());
                    }

                    platformParent = MPF_MovingPlatformPart.Cast(root);
                    if (platformParent)
                    {
                        supportType = "raycast";
                        break;
                    }
                }
            }
        }

        if (!platformParent)
        {
            m_MPF_DebugLastPos = GetPosition();
            m_MPF_DebugLastOri = GetOrientation();
            return;
        }

        vector currentPos = GetPosition();
        vector currentOri = GetOrientation();
        float posDelta = vector.Distance(currentPos, m_MPF_DebugLastPos);
        float yawDelta = Math.AbsFloat(currentOri[0] - m_MPF_DebugLastOri[0]);
        float rollDelta = Math.AbsFloat(currentOri[2] - m_MPF_DebugLastOri[2]);
        int now = GetGame().GetTime();

        if (posDelta > 0.03 || yawDelta > 1.0 || rollDelta > 1.0)
        {
            MPF_DebugScreen(string.Format("%1DeltaA dt=%2 support=%3 playerPos=%4 playerOri=%5 posDelta=%6 yawDelta=%7",
                MPF_PLAYER_LOG_PREFIX,
                dt,
                supportType,
                currentPos.ToString(false),
                currentOri.ToString(false),
                posDelta,
                yawDelta));
            MPF_DebugScreen(string.Format("%1DeltaB rollDelta=%2 platformVel=%3 platformPos=%4",
                MPF_PLAYER_LOG_PREFIX,
                rollDelta,
                platformParent.MPF_GetVelocityF(),
                platformParent.GetPosition().ToString(false)));
        }
        else if (now >= m_MPF_DebugNextLogMs)
        {
            m_MPF_DebugNextLogMs = now + 1000;
            MPF_DebugScreen(string.Format("%1TickA dt=%2 support=%3 playerPos=%4 playerOri=%5",
                MPF_PLAYER_LOG_PREFIX,
                dt,
                supportType,
                currentPos.ToString(false),
                currentOri.ToString(false)));
            MPF_DebugScreen(string.Format("%1TickB platformVel=%2 platformPos=%3",
                MPF_PLAYER_LOG_PREFIX,
                platformParent.MPF_GetVelocityF(),
                platformParent.GetPosition().ToString(false)));
        }

        m_MPF_DebugLastPos = currentPos;
        m_MPF_DebugLastOri = currentOri;
    }
}
