class MPF_ItemBaseLinkBufferEntry
{
    MPF_MovingPlatformPart m_PlatformTarget;
    bool m_UseLinkBufferTm;
    vector m_LinkBufferTm[4];
}

modded class ItemBase
{
    protected static ref map<ItemBase, ref MPF_ItemBaseLinkBufferEntry> s_MPF_LinkBufferMap = new map<ItemBase, ref MPF_ItemBaseLinkBufferEntry>();
    static bool s_MPF_SkipLocationChangeLinkFlag;

    override bool IsInventoryVisible()
    {
        return MPF_MovingPlatformPart.Cast(GetParent()) || super.IsInventoryVisible();
    }

    override void EEItemLocationChanged(notnull InventoryLocation oldLoc, notnull InventoryLocation newLoc)
    {
        super.EEItemLocationChanged(oldLoc, newLoc);

        if (!GetGame() || !GetGame().IsServer())
            return;

        if (oldLoc.GetType() == InventoryLocationType.GROUND)
        {
            MPF_MovingPlatformPart parentPlatform = MPF_MovingPlatformPart.Cast(GetParent());
            if (parentPlatform)
            {
                parentPlatform.MPF_UnlinkObject(this);
                s_MPF_LinkBufferMap.Remove(this);
                GetGame().GetPostUpdateQueue(CALL_CATEGORY_SYSTEM).Remove(MPF_DeferredObjectLink);
            }
        }

        if (newLoc.GetType() == InventoryLocationType.GROUND && !s_MPF_SkipLocationChangeLinkFlag)
            MPF_DoParentUpdate();
    }

    override void EEOnAfterLoad()
    {
        super.EEOnAfterLoad();
        MPF_DoParentUpdate();
    }

    void MPF_DoParentUpdate()
    {
        MPF_MovingPlatformPart parent = MPF_CheckAttachToPlatformPart();
        if (!parent)
            return;

        MPF_GetLinkBufferEntry().m_PlatformTarget = parent;
        auto callQueue = GetGame().GetPostUpdateQueue(CALL_CATEGORY_SYSTEM);
        callQueue.Remove(MPF_DeferredObjectLink);
        callQueue.Insert(MPF_DeferredObjectLink);
    }

    MPF_ItemBaseLinkBufferEntry MPF_GetLinkBufferEntry()
    {
        MPF_ItemBaseLinkBufferEntry result = s_MPF_LinkBufferMap.Get(this);
        if (!result)
        {
            result = new MPF_ItemBaseLinkBufferEntry();
            s_MPF_LinkBufferMap.Set(this, result);
        }

        return result;
    }

    protected void MPF_DeferredObjectLink()
    {
        MPF_ItemBaseLinkBufferEntry entry;
        if (!s_MPF_LinkBufferMap.Find(this, entry))
            return;

        s_MPF_LinkBufferMap.Remove(this);
        if (!entry.m_PlatformTarget)
            return;

        if (entry.m_UseLinkBufferTm)
        {
            entry.m_PlatformTarget.MPF_LinkObjectTMLocal(this, entry.m_LinkBufferTm);
            return;
        }

        entry.m_PlatformTarget.MPF_LinkObject(this);
    }

    MPF_MovingPlatformPart MPF_CheckAttachToPlatformPart()
    {
        vector contactPos;
        vector contactDir;
        int contactComponent;
        set<Object> objects = new set<Object>();

        vector minMax[2];
        GetCollisionBox(minMax);
        vector bottomCenter = GetPosition();
        bottomCenter[1] = bottomCenter[1] + minMax[0][1];
        vector start = bottomCenter + "0 0.1 0";
        vector end = bottomCenter - "0 0.1 0";
        float radius = Math.Min(minMax[1][0] - minMax[0][0], minMax[1][2] - minMax[0][2]) * 0.5;

        if (DayZPhysics.RaycastRV(start, end, contactPos, contactDir, contactComponent, objects, NULL, this, false, false, ObjIntersectGeom, radius, CollisionFlags.ALLOBJECTS))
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

                MPF_MovingPlatformPart targetPlatform = MPF_MovingPlatformPart.Cast(root);
                if (targetPlatform)
                    return targetPlatform;
            }
        }

        return null;
    }
}
