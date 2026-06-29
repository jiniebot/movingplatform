class MPF_MovingPlatformPart : BuildingBase
{
    protected const int MPF_PERSISTENCE_MAGIC = 90421;
    protected const int MPF_PERSISTENCE_VERSION = 1;
    protected const string MPF_CLIENT_LOG_PREFIX = "[MPF-CLIENT] ";
    protected const int MPF_NET_ROUTE_INDEX_MIN = -1;
    protected const int MPF_NET_ROUTE_INDEX_MAX = 127;
    protected const float MPF_NET_VELOCITY_MIN = -50.0;
    protected const float MPF_NET_VELOCITY_MAX = 50.0;

    protected float m_MPF_VelocityF;
    protected float m_MPF_InitialVelocityF;
    protected float m_MPF_VelocityLock;
    protected float m_MPF_BaseMass;
    protected float m_MPF_CargoMass;
    protected vector m_MPF_InitialPosition;
    protected vector m_MPF_ColliderMin;
    protected vector m_MPF_ColliderMax;
    protected ref array<vector> m_MPF_PathPoints;
    protected ref array<float> m_MPF_SegmentLengths;
    protected vector m_MPF_PathDir;
    protected float m_MPF_PathLength;
    protected float m_MPF_PathDistance;
    protected float m_MPF_PathProgress;
    protected float m_MPF_TurnRateDegPerSec = 180.0;
    protected int m_MPF_RouteIndex = -1;
    protected bool m_MPF_HasStoredPersistentState;
    protected float m_MPF_StoredProgress;
    protected int m_MPF_StoredDirection = 1;
    protected bool m_MPF_StoredRunning;
    protected bool m_MPF_StoredDwelling;
    protected int m_MPF_StoredDwellRemainingMs;

    protected int m_MPF_NetRouteIndex = -1;
    protected float m_MPF_NetPathProgress;
    protected float m_MPF_NetVelocityF;
    protected vector m_MPF_ClientLastPos;
    protected vector m_MPF_ClientLastOri;
    protected int m_MPF_ClientNextDebugMs;
    protected int m_MPF_ClientNextDeltaLogMs;
    protected int m_MPF_ClientNextStoppedDeltaLogMs;

    void MPF_MovingPlatformPart()
    {
        MPF_LoadStaticValues();

        RegisterNetSyncVariableInt("m_MPF_NetRouteIndex", MPF_NET_ROUTE_INDEX_MIN, MPF_NET_ROUTE_INDEX_MAX);
        RegisterNetSyncVariableFloat("m_MPF_NetPathProgress", 0.0, 1.0, 4);
        RegisterNetSyncVariableFloat("m_MPF_NetVelocityF", MPF_NET_VELOCITY_MIN, MPF_NET_VELOCITY_MAX, 3);

        if (MPF_IsMissionClient())
        {
            SetEventMask(EntityEvent.SIMULATE);
            m_MPF_ClientLastPos = GetPosition();
            m_MPF_ClientLastOri = GetOrientation();
            m_MPF_ClientNextDebugMs = GetGame().GetTime() + 1000;
            m_MPF_ClientNextDeltaLogMs = 0;
            m_MPF_ClientNextStoppedDeltaLogMs = 0;
        }
    }

    protected bool MPF_IsMissionClient()
    {
        return GetGame() && (GetGame().IsClient() || !GetGame().IsMultiplayer());
    }

    void ~MPF_MovingPlatformPart()
    {
        if (GetGame() && GetGame().IsServer() && MPF_PlatformSimulationManager.s_Instance)
            MPF_PlatformSimulationManager.s_Instance.UnregisterPlatform(this);
    }

    protected void MPF_TryRegisterWithSimulationManager()
    {
        if (!GetGame() || !GetGame().IsServer() || !MPF_PlatformSimulationManager.s_Instance)
            return;

        int routeIndex = m_MPF_RouteIndex;
        if (routeIndex < 0 && MPF_PlatformSimulationManager.MPF_GetPendingSpawnRouteIndex() < 0)
            return;

        MPF_PlatformSimulationManager.s_Instance.RegisterPlatform(this);
    }

    protected void MPF_LoadStaticValues()
    {
        string basePath = CFG_VEHICLESPATH + " " + GetType() + " ";
        m_MPF_BaseMass = GetGame().ConfigGetFloat(basePath + "SimulationModule mass");

        if (m_MPF_BaseMass <= 0.0)
            m_MPF_BaseMass = 1000.0;
    }

    protected float MPF_NormalizeAngle180(float angle)
    {
        while (angle > 180.0)
            angle -= 360.0;

        while (angle < -180.0)
            angle += 360.0;

        return angle;
    }

    protected vector MPF_GetHorizontalDirection(vector fromPos, vector toPos)
    {
        vector dir = toPos - fromPos;
        dir[1] = 0;
        if (dir.Length() <= 0.0001)
            return m_MPF_PathDir;

        return dir.Normalized();
    }

    protected vector MPF_SamplePositionAlongPath(float distance)
    {
        if (m_MPF_PathLength <= 0.001 || !m_MPF_PathPoints || m_MPF_PathPoints.Count() < 2)
            return GetPosition();

        float clampedDistance = Math.Clamp(distance, 0.0, m_MPF_PathLength);
        float remaining = clampedDistance;
        int segmentIndex = 0;
        int segmentCount = m_MPF_SegmentLengths.Count();

        for (int i = 0; i < segmentCount; i++)
        {
            float segmentLength = m_MPF_SegmentLengths[i];
            if (i == segmentCount - 1 || remaining <= segmentLength)
            {
                segmentIndex = i;
                break;
            }

            remaining -= segmentLength;
        }

        float selectedLength = m_MPF_SegmentLengths[segmentIndex];
        float t = 0.0;
        if (selectedLength > 0.001)
            t = Math.Clamp(remaining / selectedLength, 0.0, 1.0);

        vector fromPos = m_MPF_PathPoints[segmentIndex];
        vector toPos = m_MPF_PathPoints[segmentIndex + 1];
        return fromPos + ((toPos - fromPos) * t);
    }

    protected vector MPF_CalculatePathTangent(float distance)
    {
        if (m_MPF_PathLength <= 0.001)
            return m_MPF_PathDir;

        float sampleStep = Math.Clamp(m_MPF_PathLength * 0.01, 0.25, 2.0);
        float beforeDistance = Math.Max(0.0, distance - sampleStep);
        float afterDistance = Math.Min(m_MPF_PathLength, distance + sampleStep);

        if (Math.AbsFloat(afterDistance - beforeDistance) <= 0.0001)
            return m_MPF_PathDir;

        vector beforePos = MPF_SamplePositionAlongPath(beforeDistance);
        vector afterPos = MPF_SamplePositionAlongPath(afterDistance);
        vector tangent = MPF_GetHorizontalDirection(beforePos, afterPos);
        if (tangent.Length() <= 0.0001)
            return m_MPF_PathDir;

        return tangent;
    }

    protected vector MPF_CalculateFacingOrientation(vector direction, float deltaT = 0.0)
    {
        vector horizontalDir = direction;
        horizontalDir[1] = 0;
        if (horizontalDir.Length() <= 0.0001)
            return GetOrientation();

        horizontalDir.Normalize();
        vector targetOrientation = horizontalDir.VectorToAngles();

        vector orientation = GetOrientation();
        float currentYaw = orientation[0];
        float targetYaw = targetOrientation[0];
        float yawDelta = MPF_NormalizeAngle180(targetYaw - currentYaw);

        if (deltaT > 0.0 && m_MPF_TurnRateDegPerSec > 0.0)
        {
            float maxStep = m_MPF_TurnRateDegPerSec * deltaT;
            yawDelta = Math.Clamp(yawDelta, -maxStep, maxStep);
            orientation[0] = MPF_NormalizeAngle180(currentYaw + yawDelta);
        }
        else
        {
            orientation[0] = targetYaw;
        }

        // Keep only heading, zero pitch/roll.
        orientation[1] = 0;
        orientation[2] = 0;
        return orientation;
    }

    void MPF_SetTurnRateDegPerSec(float turnRateDegPerSec)
    {
        m_MPF_TurnRateDegPerSec = Math.Max(0.0, turnRateDegPerSec);
    }

    void MPF_SetRouteIndex(int routeIndex)
    {
        m_MPF_RouteIndex = routeIndex;
        m_MPF_NetRouteIndex = routeIndex;

        if (GetGame() && GetGame().IsServer())
        {
            SetSynchDirty();
            MPF_TryRegisterWithSimulationManager();
        }
    }

    int MPF_GetRouteIndex()
    {
        return m_MPF_RouteIndex;
    }

    void MPF_InitPolyline(notnull array<vector> points)
    {
        m_MPF_PathPoints = new array<vector>();
        m_MPF_SegmentLengths = new array<float>();
        m_MPF_PathLength = 0.0;

        foreach (vector point : points)
            m_MPF_PathPoints.Insert(point);

        int pointCount = m_MPF_PathPoints.Count();
        if (pointCount < 2)
        {
            m_MPF_PathDir = vector.Forward;
            m_MPF_PathDistance = 0.0;
            m_MPF_PathProgress = 0.0;
            return;
        }

        for (int i = 0; i < pointCount - 1; i++)
        {
            float segmentLength = vector.Distance(m_MPF_PathPoints[i], m_MPF_PathPoints[i + 1]);
            m_MPF_SegmentLengths.Insert(segmentLength);
            m_MPF_PathLength += segmentLength;
        }

        m_MPF_PathDir = MPF_GetHorizontalDirection(m_MPF_PathPoints[0], m_MPF_PathPoints[1]);
        if (m_MPF_PathDir.Length() <= 0.0001)
            m_MPF_PathDir = vector.Forward;

        m_MPF_PathDistance = 0.0;
        m_MPF_PathProgress = 0.0;
        MPF_SetDistanceAlongPath(0.0);
    }

    void MPF_InitPath(vector startPos, vector endPos)
    {
        array<vector> points = new array<vector>();
        points.Insert(startPos);
        points.Insert(endPos);
        MPF_InitPolyline(points);
    }

    void MPF_SaveInitialSimulationState()
    {
        m_MPF_InitialVelocityF = m_MPF_VelocityF;
        m_MPF_InitialPosition = GetPosition();
    }

    float MPF_GetInitialVelocityF()
    {
        return m_MPF_InitialVelocityF;
    }

    vector MPF_GetInitialPosition()
    {
        return m_MPF_InitialPosition;
    }

    void MPF_SetVelocityF(float velocity)
    {
        m_MPF_VelocityF = Math.Clamp(velocity, MPF_NET_VELOCITY_MIN, MPF_NET_VELOCITY_MAX);
    }

    float MPF_GetVelocityF()
    {
        return m_MPF_VelocityF;
    }

    float GetTotalMass()
    {
        return m_MPF_BaseMass + m_MPF_CargoMass;
    }

    bool MPF_IsMoving()
    {
        return Math.AbsFloat(m_MPF_VelocityF) > 0.01;
    }

    void MPF_SetVelocityLock(float velocityLock)
    {
        m_MPF_VelocityLock = velocityLock;
    }

    float MPF_GetVelocityLock()
    {
        return m_MPF_VelocityLock;
    }

    float MPF_GetPathLength()
    {
        return m_MPF_PathLength;
    }

    float MPF_GetPathDistance()
    {
        return m_MPF_PathDistance;
    }

    float MPF_GetPathProgress()
    {
        return m_MPF_PathProgress;
    }

    void MPF_SetPathProgress(float progress)
    {
        if (m_MPF_PathLength <= 0.001)
            return;

        m_MPF_PathProgress = Math.Clamp(progress, 0.0, 1.0);
        MPF_SetDistanceAlongPath(m_MPF_PathProgress * m_MPF_PathLength);
    }

    void MPF_UpdateNetState()
    {
        if (!GetGame() || !GetGame().IsServer())
            return;

        m_MPF_NetPathProgress = m_MPF_PathProgress;
        m_MPF_NetVelocityF = m_MPF_VelocityF;
        SetSynchDirty();
    }

    void MPF_StorePersistentState(float progress, int direction, bool running, bool dwelling, int dwellRemainingMs)
    {
        m_MPF_HasStoredPersistentState = true;
        m_MPF_StoredProgress = Math.Clamp(progress, 0.0, 1.0);
        if (direction < 0)
            m_MPF_StoredDirection = -1;
        else
            m_MPF_StoredDirection = 1;
        m_MPF_StoredRunning = running;
        m_MPF_StoredDwelling = dwelling;
        m_MPF_StoredDwellRemainingMs = Math.Max(0, dwellRemainingMs);
    }

    bool MPF_HasStoredPersistedState()
    {
        return m_MPF_HasStoredPersistentState;
    }

    void MPF_BuildPersistedState(out MPF_PersistedState state)
    {
        if (!state)
            state = new MPF_PersistedState();

        state.Progress = m_MPF_StoredProgress;
        state.Direction = m_MPF_StoredDirection;
        state.Running = m_MPF_StoredRunning;
        state.Dwelling = m_MPF_StoredDwelling;
        state.DwellRemainingMs = m_MPF_StoredDwellRemainingMs;
    }

    void MPF_SetDistanceAlongPath(float distance, float deltaT = 0.0)
    {
        if (m_MPF_PathLength <= 0.001 || !m_MPF_PathPoints || m_MPF_PathPoints.Count() < 2)
            return;

        float clampedDistance = Math.Clamp(distance, 0.0, m_MPF_PathLength);
        m_MPF_PathDistance = clampedDistance;
        if (m_MPF_PathLength > 0.001)
            m_MPF_PathProgress = m_MPF_PathDistance / m_MPF_PathLength;
        else
            m_MPF_PathProgress = 0.0;

        float remaining = m_MPF_PathDistance;
        int segmentIndex = 0;
        int segmentCount = m_MPF_SegmentLengths.Count();

        for (int i = 0; i < segmentCount; i++)
        {
            float segmentLength = m_MPF_SegmentLengths[i];
            if (i == segmentCount - 1 || remaining <= segmentLength)
            {
                segmentIndex = i;
                break;
            }

            remaining -= segmentLength;
        }

        float selectedLength = m_MPF_SegmentLengths[segmentIndex];
        float t = 0.0;
        if (selectedLength > 0.001)
            t = Math.Clamp(remaining / selectedLength, 0.0, 1.0);

        vector fromPos = m_MPF_PathPoints[segmentIndex];
        vector toPos = m_MPF_PathPoints[segmentIndex + 1];
        vector nextPos = fromPos + ((toPos - fromPos) * t);

        vector nextDir = MPF_CalculatePathTangent(clampedDistance);
        if (nextDir.Length() > 0.0001)
            m_MPF_PathDir = nextDir;

        vector nextOrientation = MPF_CalculateFacingOrientation(m_MPF_PathDir, deltaT);

        vector tm[4];
        Math3D.YawPitchRollMatrix(nextOrientation, tm);
        tm[3] = nextPos;

        if (deltaT > 0)
        {
            MoveInTime(tm, deltaT);
        }
        else
        {
            SetTransform(tm);
        }

        Update();
    }

    vector MPF_GetPathDirection()
    {
        return m_MPF_PathDir;
    }

    bool MPF_ApplyImpulse(vector impulse)
    {
        if (m_MPF_PathLength <= 0.001)
            return false;

        float totalMass = GetTotalMass();
        if (totalMass <= 0.001)
            return false;

        vector direction = GetDirection().Normalized();
        float acceleration = vector.Dot(direction, impulse) / totalMass;
        if ((acceleration > 0 && m_MPF_VelocityLock > 0) || (acceleration < 0 && m_MPF_VelocityLock < 0))
            return false;

        MPF_SetVelocityF(m_MPF_VelocityF + acceleration);
        return true;
    }

    float MPF_Move(float amount, float interpolateDeltaT = 0.0, bool directDistance = false, bool allowVelocityUnlock = false)
    {
        if (amount == 0.0 || m_MPF_PathLength <= 0.001)
            return 0.0;

        if ((amount > 0 && m_MPF_VelocityLock > 0) || (amount < 0 && m_MPF_VelocityLock < 0))
            return 0.0;

        if (allowVelocityUnlock)
            MPF_SetVelocityLock(0);

        float maxForward = m_MPF_PathLength - m_MPF_PathDistance;
        float maxBackward = -m_MPF_PathDistance;

        float clampedAmount = amount;
        if (clampedAmount > maxForward)
            clampedAmount = maxForward;
        if (clampedAmount < maxBackward)
            clampedAmount = maxBackward;

        float nextDistance = m_MPF_PathDistance + clampedAmount;
        MPF_SetDistanceAlongPath(nextDistance, interpolateDeltaT);

        return clampedAmount;
    }

    float MPF_Move(vector velocity, float interpolateDeltaT = 0.0, bool directDistance = false, bool allowVelocityUnlock = false)
    {
        return MPF_Move(vector.Dot(GetDirection().Normalized(), velocity), interpolateDeltaT, directDistance, allowVelocityUnlock);
    }

    void MPF_PinPosition()
    {
        vector tm[4];
        GetTransform(tm);
        SetTransform(tm);
        Update();
    }

    bool MPF_LinkObject(Object obj)
    {
        vector tmObject[4];
        obj.GetTransform(tmObject);
        return MPF_LinkObjectTM(obj, tmObject);
    }

    bool MPF_LinkObjectTM(Object obj, vector tmObject[4])
    {
        vector tmParent[4];
        GetTransform(tmParent);

        vector tmLocal[4];
        Math3D.MatrixInvMultiply4(tmParent, tmObject, tmLocal);
        return MPF_LinkObjectTMLocal(obj, tmLocal);
    }

    bool MPF_LinkObjectTMLocal(Object obj, vector tmLocal[4])
    {
        if (PlayerBase.Cast(obj))
            return false;

        Object parent = Object.Cast(obj.GetParent());
        MPF_MovingPlatformPart platformParent = MPF_MovingPlatformPart.Cast(parent);

        if (platformParent && platformParent == this)
        {
            obj.SetTransform(tmLocal);
        }
        else
        {
            if ((parent && !platformParent) || (platformParent && !platformParent.MPF_UnlinkObject(obj)) || obj.GetParent())
                return false;

            obj.SetTransform(tmLocal);
            AddChild(obj, -1, false);
        }

        obj.Update();
        Update();
        return true;
    }

    bool MPF_UnlinkObject(Object obj)
    {
        if (PlayerBase.Cast(obj))
            return false;

        MPF_MovingPlatformPart platformParent = MPF_MovingPlatformPart.Cast(Object.Cast(obj.GetParent()));
        if (platformParent != this)
            return false;

        platformParent.RemoveChild(obj, true);
        platformParent.Update();
        obj.Update();
        return true;
    }

    override void OnCreatePhysics()
    {
        dBodySetInteractionLayer(this, PhxInteractionLayers.VEHICLE);
    }

    override void EEInit()
    {
        super.EEInit();

        MPF_TryRegisterWithSimulationManager();
    }

    override void EEOnAfterLoad()
    {
        super.EEOnAfterLoad();

        MPF_TryRegisterWithSimulationManager();
    }

    override void OnVariablesSynchronized()
    {
        super.OnVariablesSynchronized();

        if (!MPF_IsMissionClient())
            return;
    }

    override void EOnSimulate(IEntity other, float dt)
    {
        if (!MPF_IsMissionClient())
            return;

        vector currentPos = GetPosition();
        vector currentOri = GetOrientation();
        float posDelta = vector.Distance(currentPos, m_MPF_ClientLastPos);
        float yawDelta = Math.AbsFloat(MPF_NormalizeAngle180(currentOri[0] - m_MPF_ClientLastOri[0]));
        float speedAbs = Math.AbsFloat(m_MPF_NetVelocityF);
        int now = GetGame().GetTime();

        if ((posDelta > 0.02 || yawDelta > 0.25) && now >= m_MPF_ClientNextDeltaLogMs)
        {
            m_MPF_ClientNextDeltaLogMs = now + 750;
            Print(string.Format("%1Delta dt=%2 posDelta=%3 yawDelta=%4 pos=%5 ori=%6 netProgress=%7 netVel=%8",
                MPF_CLIENT_LOG_PREFIX,
                dt,
                posDelta,
                yawDelta,
                currentPos.ToString(false),
                currentOri.ToString(false),
                m_MPF_NetPathProgress,
                m_MPF_NetVelocityF));
        }
        else if (speedAbs <= 0.05 && (posDelta > 0.001 || yawDelta > 0.01) && now >= m_MPF_ClientNextStoppedDeltaLogMs)
        {
            m_MPF_ClientNextStoppedDeltaLogMs = now + 750;
            Print(string.Format("%1StoppedDelta dt=%2 posDelta=%3 yawDelta=%4 pos=%5 ori=%6 netProgress=%7 netVel=%8",
                MPF_CLIENT_LOG_PREFIX,
                dt,
                posDelta,
                yawDelta,
                currentPos.ToString(false),
                currentOri.ToString(false),
                m_MPF_NetPathProgress,
                m_MPF_NetVelocityF));
        }
        else if (now >= m_MPF_ClientNextDebugMs)
        {
            m_MPF_ClientNextDebugMs = now + 3000;
            Print(string.Format("%1Tick dt=%2 pos=%3 ori=%4 netProgress=%5 netVel=%6",
                MPF_CLIENT_LOG_PREFIX,
                dt,
                currentPos.ToString(false),
                currentOri.ToString(false),
                m_MPF_NetPathProgress,
                m_MPF_NetVelocityF));
        }

        m_MPF_ClientLastPos = currentPos;
        m_MPF_ClientLastOri = currentOri;
    }

    override void OnStoreSave(ParamsWriteContext ctx)
    {
        super.OnStoreSave(ctx);

        ctx.Write(MPF_PERSISTENCE_MAGIC);
        ctx.Write(MPF_PERSISTENCE_VERSION);
        ctx.Write(m_MPF_RouteIndex);
        ctx.Write(m_MPF_HasStoredPersistentState);
        if (m_MPF_HasStoredPersistentState)
        {
            ctx.Write(m_MPF_StoredProgress);
            ctx.Write(m_MPF_StoredDirection);
            ctx.Write(m_MPF_StoredRunning);
            ctx.Write(m_MPF_StoredDwelling);
            ctx.Write(m_MPF_StoredDwellRemainingMs);
        }
    }

    override bool OnStoreLoad(ParamsReadContext ctx, int version)
    {
        if (!super.OnStoreLoad(ctx, version))
            return false;

        int headerValue;
        if (!ctx.Read(headerValue))
            return false;

        if (headerValue == MPF_PERSISTENCE_MAGIC)
        {
            int dataVersion;
            if (!ctx.Read(dataVersion))
                return false;

            if (dataVersion != MPF_PERSISTENCE_VERSION)
                return false;

            if (!ctx.Read(m_MPF_RouteIndex))
                return false;
        }
        else
        {
            // Backward compatibility: pre-versioned saves wrote route index first.
            m_MPF_RouteIndex = headerValue;
        }

        m_MPF_NetRouteIndex = m_MPF_RouteIndex;

        if (!ctx.Read(m_MPF_HasStoredPersistentState))
            return false;

        if (m_MPF_HasStoredPersistentState)
        {
            if (!ctx.Read(m_MPF_StoredProgress))
                return false;
            if (!ctx.Read(m_MPF_StoredDirection))
                return false;
            if (!ctx.Read(m_MPF_StoredRunning))
                return false;
            if (!ctx.Read(m_MPF_StoredDwelling))
                return false;
            if (!ctx.Read(m_MPF_StoredDwellRemainingMs))
                return false;
        }

        return true;
    }

    void MPF_RefreshCollider()
    {
        vector bbox[2];
        GetCollisionBox(bbox);
        m_MPF_ColliderMin = bbox[0];
        m_MPF_ColliderMax = bbox[1];
    }

    vector MPF_GetColliderMin()
    {
        if (m_MPF_ColliderMin == vector.Zero && m_MPF_ColliderMax == vector.Zero)
            MPF_RefreshCollider();

        return m_MPF_ColliderMin;
    }

    vector MPF_GetColliderMax()
    {
        if (m_MPF_ColliderMin == vector.Zero && m_MPF_ColliderMax == vector.Zero)
            MPF_RefreshCollider();

        return m_MPF_ColliderMax;
    }

    float MPF_GetObjectWidth()
    {
        vector min = MPF_GetColliderMin();
        vector max = MPF_GetColliderMax();
        return Math.AbsFloat(max[0] - min[0]);
    }

    float MPF_GetObjectHeight()
    {
        vector min = MPF_GetColliderMin();
        vector max = MPF_GetColliderMax();
        return Math.AbsFloat(max[1] - min[1]);
    }

    float MPF_GetObjectLength()
    {
        vector min = MPF_GetColliderMin();
        vector max = MPF_GetColliderMax();
        return Math.AbsFloat(max[2] - min[2]);
    }
}
