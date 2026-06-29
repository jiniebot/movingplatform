modded class PlaceObjectActionReciveData
{
    MPF_MovingPlatformPart m_MPF_Parent;
    vector m_MPF_TmLocal[4];
}

modded class PlaceObjectActionData
{
    MPF_MovingPlatformPart m_MPF_Parent;
    vector m_MPF_TmLocal[4];
}

modded class ActionDeployObject
{
    override bool SetupAction(PlayerBase player, ActionTarget target, ItemBase item, out ActionData action_data, Param extra_data = NULL)
    {
        if (!super.SetupAction(player, target, item, action_data, extra_data))
            return false;

        if (GetGame().IsClient())
        {
            ItemBase holoEntity = ItemBase.Cast(player.GetHologramLocal().GetProjectionEntity());
            if (holoEntity)
            {
                MPF_MovingPlatformPart parent = holoEntity.MPF_CheckAttachToPlatformPart();
                if (parent)
                {
                    parent.MPF_LinkObject(holoEntity);

                    PlaceObjectActionData placeActionData = PlaceObjectActionData.Cast(action_data);
                    placeActionData.m_MPF_Parent = parent;

                    vector tmParent[4];
                    parent.GetTransform(tmParent);
                    vector tmObject[4];
                    holoEntity.GetTransform(tmObject);
                    Math3D.MatrixInvMultiply4(tmParent, tmObject, placeActionData.m_MPF_TmLocal);
                }
            }
        }

        return true;
    }

    override void OnStartServer(ActionData action_data)
    {
        PlaceObjectActionData poActionData = PlaceObjectActionData.Cast(action_data);
        if (GetGame().IsMultiplayer() && poActionData.m_MPF_Parent)
            MPF_CalculateCurrentPose(poActionData, poActionData.m_Position, poActionData.m_Orientation);

        super.OnStartServer(action_data);
    }

    override bool ActionConditionContinue(ActionData action_data)
    {
        if (!super.ActionConditionContinue(action_data))
            return false;

        PlaceObjectActionData placeActionData = PlaceObjectActionData.Cast(action_data);
        if (placeActionData.m_MPF_Parent)
        {
            vector worldPos = placeActionData.m_MPF_Parent.ModelToWorld(placeActionData.m_MPF_TmLocal[3]);
            vector playerRootPos = action_data.m_Player.GetPosition();
            vector playerHeadPos;
            MiscGameplayFunctions.GetHeadBonePos(action_data.m_Player, playerHeadPos);

            if ((vector.DistanceSq(worldPos, playerRootPos) > 4) && (vector.DistanceSq(worldPos, playerHeadPos) > 4))
                return false;
        }

        return true;
    }

    override void OnFinishProgressServer(ActionData action_data)
    {
        PlaceObjectActionData poActionData = PlaceObjectActionData.Cast(action_data);
        if (poActionData.m_MPF_Parent)
        {
            vector position;
            vector orientation;
            MPF_CalculateCurrentPose(poActionData, position, orientation);
            action_data.m_Player.SetLocalProjectionPosition(position);
            action_data.m_Player.SetLocalProjectionOrientation(orientation);
        }

        super.OnFinishProgressServer(action_data);
    }

    override void MoveEntityToFinalPosition(ActionData action_data, vector position, vector orientation)
    {
        PlaceObjectActionData poActionData = PlaceObjectActionData.Cast(action_data);
        if (poActionData.m_MPF_Parent)
        {
            MPF_MovingPlatformPart parentPlatform = MPF_MovingPlatformPart.Cast(action_data.m_MainItem.GetParent());
            if (parentPlatform && parentPlatform == poActionData.m_MPF_Parent)
            {
                action_data.m_MainItem.SetTransform(poActionData.m_MPF_TmLocal);
                action_data.m_MainItem.Update();
                return;
            }

            MPF_ItemBaseLinkBufferEntry bufferEntry = action_data.m_MainItem.MPF_GetLinkBufferEntry();
            bufferEntry.m_UseLinkBufferTm = true;
            copyarray(bufferEntry.m_LinkBufferTm, poActionData.m_MPF_TmLocal);
        }

        super.MoveEntityToFinalPosition(action_data, position, orientation);
    }

    override void WriteToContext(ParamsWriteContext ctx, ActionData action_data)
    {
        super.WriteToContext(ctx, action_data);

        PlaceObjectActionData placeActionData = PlaceObjectActionData.Cast(action_data);
        ctx.Write(placeActionData.m_MPF_Parent);
        if (placeActionData.m_MPF_Parent)
            ctx.Write(placeActionData.m_MPF_TmLocal);
    }

    override bool ReadFromContext(ParamsReadContext ctx, out ActionReciveData action_recive_data)
    {
        if (!super.ReadFromContext(ctx, action_recive_data))
            return false;

        PlaceObjectActionReciveData placeActionReceiveData = PlaceObjectActionReciveData.Cast(action_recive_data);
        ctx.Read(placeActionReceiveData.m_MPF_Parent);
        if (placeActionReceiveData.m_MPF_Parent)
            ctx.Read(placeActionReceiveData.m_MPF_TmLocal);

        return true;
    }

    override void HandleReciveData(ActionReciveData action_recive_data, ActionData action_data)
    {
        super.HandleReciveData(action_recive_data, action_data);

        PlaceObjectActionReciveData placeActionReceiveData = PlaceObjectActionReciveData.Cast(action_recive_data);
        PlaceObjectActionData placeActionData = PlaceObjectActionData.Cast(action_data);
        placeActionData.m_MPF_Parent = placeActionReceiveData.m_MPF_Parent;
        copyarray(placeActionData.m_MPF_TmLocal, placeActionReceiveData.m_MPF_TmLocal);
    }

    protected void MPF_CalculateCurrentPose(PlaceObjectActionData poActionData, out vector position, out vector orientation)
    {
        vector tmParent[4];
        poActionData.m_MPF_Parent.GetTransform(tmParent);

        vector tmFinal[4];
        Math3D.MatrixMultiply4(tmParent, poActionData.m_MPF_TmLocal, tmFinal);

        position = tmFinal[3];
        orientation = Math3D.MatrixToAngles(tmFinal);
    }
}
