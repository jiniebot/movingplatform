class MPF_MovingPlatformPart : BuildingBase
{
    protected float m_MPF_VelocityF;
    protected float m_MPF_InitialVelocityF;
    protected float m_MPF_VelocityLock;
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

    protected void MPF_SetFacingFromDirection(vector direction, float deltaT = 0.0)
    {
        vector horizontalDir = direction;
        horizontalDir[1] = 0;
        if (horizontalDir.Length() <= 0.0001)
            return;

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
        SetOrientation(orientation);
    }

    void MPF_SetTurnRateDegPerSec(float turnRateDegPerSec)
    {
        m_MPF_TurnRateDegPerSec = Math.Max(0.0, turnRateDegPerSec);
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
        m_MPF_VelocityF = velocity;
    }

    float MPF_GetVelocityF()
    {
        return m_MPF_VelocityF;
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

        vector nextDir = MPF_GetHorizontalDirection(fromPos, toPos);
        if (nextDir.Length() > 0.0001)
            m_MPF_PathDir = nextDir;

        MPF_SetFacingFromDirection(m_MPF_PathDir, deltaT);

        if (deltaT > 0)
        {
            vector tm[4];
            GetTransform(tm);
            tm[3] = nextPos;
            MoveInTime(tm, deltaT);
        }
        else
        {
            SetPosition(nextPos);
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

        float acceleration = vector.Dot(m_MPF_PathDir, impulse);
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
        return MPF_Move(vector.Dot(m_MPF_PathDir, velocity), interpolateDeltaT, directDistance, allowVelocityUnlock);
    }

    void MPF_PinPosition()
    {
        vector tm[4];
        GetTransform(tm);
        SetTransform(tm);
        Update();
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
