class MPF_ContactResult
{
    vector Position;
    vector Normal;
    float PenetrationDepth;
    float ZPenetrationLS;
}

class MPF_PersistedState
{
    float Progress;
    int Direction;
    bool Running;
    bool Dwelling;
    int DwellRemainingMs;
}

class MPF_RouteDefinition
{
    string Id;
    ref array<vector> Points = new array<vector>();
    ref array<int> StopPointIndices = new array<int>();
    float MaxSpeedMps;
    float RampUpMps2;
    float RampDownMps2;
    float TurnRateDegPerSec;
    int DwellDurationMs;
}

class MPF_CollisionOverlapCallback : CollisionOverlapCallback
{
    MPF_MovingPlatformPart m_Platform;
    float m_VelocityOriginZLS;
    vector m_PartMin;
    vector m_PartMax;
    ref map<Object, ref MPF_ContactResult> m_Contacts = new map<Object, ref MPF_ContactResult>();
    int m_DebugRawContacts;
    int m_DebugRejectInvalidOrType;
    int m_DebugRejectNoPlatform;
    int m_DebugRejectBounds;
    int m_DebugAccepted;

    void MPF_ResetDebugCounters()
    {
        m_DebugRawContacts = 0;
        m_DebugRejectInvalidOrType = 0;
        m_DebugRejectNoPlatform = 0;
        m_DebugRejectBounds = 0;
        m_DebugAccepted = 0;
    }

    bool CanCollideWith(Object other)
    {
        if (MPF_Misc_GetRootParent(other) == m_Platform)
            return false;

        if (MPF_MovingPlatformPart.Cast(other) || Transport.Cast(other) || PlayerBase.Cast(other) || DayZCreatureAI.Cast(other))
            return true;

        return false;
    }

    bool CanApplyImpulse(Object other)
    {
        return MPF_MovingPlatformPart.Cast(other) || Transport.Cast(other) || IsAnimatedBody(other);
    }

    bool IsAnimatedBody(Object other)
    {
        return PlayerBase.Cast(other) || DayZCreatureAI.Cast(other);
    }

    override bool OnContact(IEntity other, Contact contact)
    {
        m_DebugRawContacts++;

        Object otherObject = Object.Cast(other);
        if (!otherObject || !CanCollideWith(otherObject))
        {
            m_DebugRejectInvalidOrType++;
            return true;
        }

        if (!m_Platform)
        {
            m_DebugRejectNoPlatform++;
            return true;
        }

        if (!MPF_MovingPlatformPart.Cast(otherObject))
            contact.Position = contact.Position + (contact.Normal * 0.04);

        vector contactLS = m_Platform.WorldToModel(contact.Position);
        float zOverlapLS = contactLS[2];

        contact.Normal = otherObject.GetPosition() - m_Platform.GetPosition();
        contact.Normal.Normalize();
        if (contact.Normal == vector.Zero)
            contact.Normal = "0 1 0";

        if (zOverlapLS >= 0)
            contact.PenetrationDepth = m_PartMax[2] - zOverlapLS;
        else
            contact.PenetrationDepth = zOverlapLS + m_PartMax[2];

        if (!IsAnimatedBody(otherObject))
        {
            MPF_MovingPlatformPart otherPartForBounds = MPF_MovingPlatformPart.Cast(otherObject);
            if (otherPartForBounds && !Math.IsPointInRectangle(
                otherPartForBounds.MPF_GetColliderMin(),
                otherPartForBounds.MPF_GetColliderMax(),
                otherPartForBounds.WorldToModel(contact.Position + (contact.Normal * contact.PenetrationDepth))))
            {
                m_DebugRejectBounds++;
                return true;
            }

            if (!Math.IsPointInRectangle(m_PartMin, m_PartMax, contactLS))
            {
                m_DebugRejectBounds++;
                return true;
            }
        }

        float zDistance = Math.AbsFloat(zOverlapLS - m_VelocityOriginZLS);

        MPF_ContactResult existing;
        if (m_Contacts.Find(otherObject, existing))
        {
            if (zDistance < Math.AbsFloat(existing.ZPenetrationLS - m_VelocityOriginZLS))
            {
                existing.Position = contact.Position;
                existing.Normal = contact.Normal;
                existing.PenetrationDepth = contact.PenetrationDepth;
                existing.ZPenetrationLS = zOverlapLS;
            }
        }
        else
        {
            MPF_ContactResult result = new MPF_ContactResult();
            result.Position = contact.Position;
            result.Normal = contact.Normal;
            result.PenetrationDepth = contact.PenetrationDepth;
            result.ZPenetrationLS = zOverlapLS;
            m_Contacts.Set(otherObject, result);
        }

        m_DebugAccepted++;

        return true;
    }
}

Object MPF_Misc_GetRootParent(Object other)
{
    Object current = other;
    Object parent = Object.Cast(current.GetParent());
    while (parent)
    {
        current = parent;
        parent = Object.Cast(current.GetParent());
    }

    return current;
}

class MPF_PlatformSimulation
{
    protected const string LOG_PREFIX = "[MPF] ";
    protected const int MPF_DEBUG_CONTACT_LOG_LIMIT = 4;

    protected MPF_MovingPlatformPart m_Platform;
    protected MPF_RouteDefinition m_Route;
    protected float m_Progress;
    protected int m_Direction;
    protected float m_PathLength;
    protected ref array<float> m_StopDistances;
    protected int m_TargetStopSlot;
    protected float m_MaxSpeedMps;
    protected float m_RampUpMps2;
    protected float m_RampDownMps2;
    protected int m_DwellDurationMs;
    protected float m_CurrentSpeedMps;
    protected int m_NextHeartbeatMs;
    protected int m_LastResolvedPlayers;
    protected ref MPF_CollisionOverlapCallback m_OverlapCallback;
    protected int m_DebugCandidates;
    protected int m_DebugPlayerCandidates;
    protected int m_DebugRejectSafeHeight;
    protected int m_DebugRejectNoEntity;
    protected int m_DebugImpulseApplied;
    protected int m_DebugVelocityLocks;
    protected int m_DebugStallEvents;
    protected ref array<string> m_DebugRecentContacts;

    protected bool m_Running;
    protected bool m_Dwelling;
    protected bool m_DwellResumeScheduled;
    protected int m_DwellResumeAtMs;
    protected void ClearDwellResumeSchedule()
    {
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).Remove(this.ResumeFromDwell);
        m_DwellResumeScheduled = false;
        m_DwellResumeAtMs = 0;
    }

    protected void ScheduleDwellResume(int delayMs)
    {
        if (delayMs < 1)
            delayMs = 1;

        ClearDwellResumeSchedule();
        GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(this.ResumeFromDwell, delayMs, false);
        m_DwellResumeScheduled = true;
        m_DwellResumeAtMs = GetGame().GetTime() + delayMs;
        Print(string.Format("%1DwellScheduled %2 ms", LOG_PREFIX, delayMs));
    }

    protected int GetDwellRemainingMs()
    {
        if (!m_Dwelling || !m_DwellResumeScheduled)
            return 0;

        int remaining = m_DwellResumeAtMs - GetGame().GetTime();
        if (remaining < 0)
            remaining = 0;

        return remaining;
    }

    protected void BeginEndpointDwell(int directionAfterDwell)
    {
        Stop();
        m_Direction = directionAfterDwell;
        m_Dwelling = true;
        ScheduleDwellResume(m_DwellDurationMs);
    }

    protected bool BuildStopDistances()
    {
        m_StopDistances = new array<float>();
        if (!m_Route || !m_Route.Points || m_Route.Points.Count() < 2)
            return false;

        if (!m_Route.StopPointIndices || m_Route.StopPointIndices.Count() < 2)
            return false;

        ref array<float> cumulative = new array<float>();
        cumulative.Resize(m_Route.Points.Count());
        cumulative[0] = 0.0;

        for (int i = 1; i < m_Route.Points.Count(); i++)
            cumulative[i] = cumulative[i - 1] + vector.Distance(m_Route.Points[i - 1], m_Route.Points[i]);

        int lastPointIdx = -1;
        foreach (int pointIdx : m_Route.StopPointIndices)
        {
            if (pointIdx < 0 || pointIdx >= cumulative.Count())
                continue;

            if (pointIdx <= lastPointIdx)
                continue;

            m_StopDistances.Insert(cumulative[pointIdx]);
            lastPointIdx = pointIdx;
        }

        return m_StopDistances.Count() >= 2;
    }

    protected bool ResolveTargetStopFromState()
    {
        if (!m_StopDistances || m_StopDistances.Count() < 2)
            return false;

        float currentDistance = m_Platform.MPF_GetPathDistance();
        float epsilon = 0.001;

        if (m_Direction >= 0)
        {
            for (int forward = 0; forward < m_StopDistances.Count(); forward++)
            {
                if (m_StopDistances[forward] > (currentDistance + epsilon))
                {
                    m_TargetStopSlot = forward;
                    return true;
                }
            }

            m_Direction = -1;
            for (int reverse = m_StopDistances.Count() - 1; reverse >= 0; reverse--)
            {
                if (m_StopDistances[reverse] < (currentDistance - epsilon))
                {
                    m_TargetStopSlot = reverse;
                    return true;
                }
            }

            m_TargetStopSlot = m_StopDistances.Count() - 1;
            return true;
        }

        for (int backward = m_StopDistances.Count() - 1; backward >= 0; backward--)
        {
            if (m_StopDistances[backward] < (currentDistance - epsilon))
            {
                m_TargetStopSlot = backward;
                return true;
            }
        }

        m_Direction = 1;
        for (int nextForward = 0; nextForward < m_StopDistances.Count(); nextForward++)
        {
            if (m_StopDistances[nextForward] > (currentDistance + epsilon))
            {
                m_TargetStopSlot = nextForward;
                return true;
            }
        }

        m_TargetStopSlot = 0;
        return true;
    }

    protected int ComputeDirectionAfterReachedStop(int reachedStopSlot)
    {
        int lastStop = m_StopDistances.Count() - 1;
        if (reachedStopSlot <= 0)
            return 1;

        if (reachedStopSlot >= lastStop)
            return -1;

        if (m_Direction >= 0)
            return 1;

        return -1;
    }

    protected int ComputeNextTargetStopSlot(int reachedStopSlot, int nextDirection)
    {
        int lastStop = m_StopDistances.Count() - 1;
        if (nextDirection > 0)
            return Math.Clamp(reachedStopSlot + 1, 0, lastStop);

        return Math.Clamp(reachedStopSlot - 1, 0, lastStop);
    }

    void ResumeFromDwell()
    {
        int waited = m_DwellDurationMs;
        if (m_DwellResumeAtMs > 0)
            waited = Math.Max(0, GetGame().GetTime() - (m_DwellResumeAtMs - m_DwellDurationMs));

        ClearDwellResumeSchedule();

        if (!m_Dwelling)
            return;

        Print(string.Format("%1DwellResume after %2 ms", LOG_PREFIX, waited));
        m_Dwelling = false;
        Start();
    }

    void Start()
    {
        m_Dwelling = false;
        ClearDwellResumeSchedule();
        m_Running = true;
        m_Platform.MPF_UpdateNetState();
        Print(LOG_PREFIX + "Start()");
    }

    void Stop()
    {
        m_Dwelling = false;
        ClearDwellResumeSchedule();
        m_Running = false;
        m_CurrentSpeedMps = 0;
        m_Platform.MPF_SetVelocityF(0);
        m_Platform.MPF_SetVelocityLock(0);
        m_Platform.MPF_UpdateNetState();
        Print(LOG_PREFIX + "Stop()");
    }

    protected float ComputeTargetSpeedForEndpoint(float remainingDistance)
    {
        float maxSpeed = m_MaxSpeedMps;
        if (m_RampDownMps2 > 0.001)
        {
            float brakingSpeed = Math.Sqrt(Math.Max(0, 2.0 * m_RampDownMps2 * Math.Max(0.0, remainingDistance)));
            maxSpeed = Math.Min(maxSpeed, brakingSpeed);
        }

        return Math.Max(0.0, maxSpeed);
    }

    protected void StepSpeedTowards(float targetSpeed, float dt)
    {
        float maxDelta = m_RampUpMps2 * dt;
        if (targetSpeed < m_CurrentSpeedMps)
            maxDelta = m_RampDownMps2 * dt;

        if (maxDelta <= 0)
        {
            m_CurrentSpeedMps = targetSpeed;
            return;
        }

        if (m_CurrentSpeedMps < targetSpeed)
            m_CurrentSpeedMps = Math.Min(targetSpeed, m_CurrentSpeedMps + maxDelta);
        else
            m_CurrentSpeedMps = Math.Max(targetSpeed, m_CurrentSpeedMps - maxDelta);
    }

    bool IsRunning()
    {
        return m_Running;
    }

    void Shutdown()
    {
        ClearDwellResumeSchedule();
    }

    void GetPersistedState(out MPF_PersistedState state)
    {
        if (!state)
            state = new MPF_PersistedState();

        state.Progress = m_Progress;
        state.Direction = m_Direction;
        state.Running = m_Running;
        state.Dwelling = m_Dwelling;
        state.DwellRemainingMs = GetDwellRemainingMs();

        if (m_Platform)
            m_Platform.MPF_StorePersistentState(state.Progress, state.Direction, state.Running, state.Dwelling, state.DwellRemainingMs);
    }

    bool ApplyPersistedState(MPF_PersistedState state)
    {
        if (!state || !m_Platform)
            return false;

        m_Progress = Math.Clamp(state.Progress, 0.0, 1.0);
        if (state.Direction < 0)
            m_Direction = -1;
        else
            m_Direction = 1;

        m_Platform.MPF_SetPathProgress(m_Progress);
        m_Platform.MPF_SetVelocityF(0);
        m_Platform.MPF_SetVelocityLock(0);
        m_Platform.MPF_UpdateNetState();

        m_Dwelling = false;
        Stop();
        ResolveTargetStopFromState();

        if (state.Dwelling)
        {
            m_Dwelling = true;
            ScheduleDwellResume(state.DwellRemainingMs);
        }
        else if (state.Running)
        {
            Start();
        }

        m_Platform.MPF_StorePersistentState(m_Progress, m_Direction, m_Running, m_Dwelling, GetDwellRemainingMs());

        return true;
    }

    bool Init(MPF_MovingPlatformPart platform, MPF_RouteDefinition route)
    {
        if (!platform || !route || !route.Points || route.Points.Count() < 2)
            return false;

        m_Platform = platform;
        m_Route = route;
        m_MaxSpeedMps = Math.Max(0.01, route.MaxSpeedMps);
        m_RampUpMps2 = Math.Max(0.01, route.RampUpMps2);
        m_RampDownMps2 = Math.Max(0.01, route.RampDownMps2);
        m_DwellDurationMs = Math.Max(1, route.DwellDurationMs);
        m_Progress = 0.0;
        m_Direction = 1;
        m_CurrentSpeedMps = 0;
        m_LastResolvedPlayers = 0;
        m_NextHeartbeatMs = GetGame().GetTime() + 5000;
        m_OverlapCallback = new MPF_CollisionOverlapCallback();
        m_OverlapCallback.m_Platform = platform;
        m_DebugRecentContacts = new array<string>();

        m_Platform.MPF_InitPolyline(route.Points);
        m_Platform.MPF_SetTurnRateDegPerSec(route.TurnRateDegPerSec);
        m_PathLength = m_Platform.MPF_GetPathLength();
        if (!BuildStopDistances())
        {
            Print(string.Format("%1Route %2 has invalid stop setup. Need at least 2 valid stop points.", LOG_PREFIX, route.Id));
            return false;
        }

        m_Running = false;
        m_Dwelling = false;
        m_DwellResumeScheduled = false;
        m_DwellResumeAtMs = 0;
        m_TargetStopSlot = 0;
        ResolveTargetStopFromState();
        Start();
        m_Platform.MPF_StorePersistentState(m_Progress, m_Direction, m_Running, m_Dwelling, GetDwellRemainingMs());
        return m_PathLength > 0.01;
    }

    void SimulatePhase1(float dt)
    {
        if (!m_Platform)
            return;

        // Always save initial state first so Phase2 delta is always fresh
        m_Platform.MPF_SaveInitialSimulationState();

        if (!m_Running)
            return;

        if (!ResolveTargetStopFromState())
            return;

        float targetStopDistance = m_StopDistances[m_TargetStopSlot];
        float currentDistance = m_Platform.MPF_GetPathDistance();
        if (targetStopDistance > currentDistance)
            m_Direction = 1;
        else if (targetStopDistance < currentDistance)
            m_Direction = -1;

        float remainingDistance = Math.AbsFloat(targetStopDistance - currentDistance);

        float targetSpeed = ComputeTargetSpeedForEndpoint(remainingDistance);
        StepSpeedTowards(targetSpeed, dt);

        float velocityF = m_CurrentSpeedMps * m_Direction;
        float velocityLock = m_Platform.MPF_GetVelocityLock();
        if ((velocityF > 0 && velocityLock > 0) || (velocityF < 0 && velocityLock < 0))
            velocityF = 0;

        float desiredDistance = velocityF * dt;
        float actualDistance = m_Platform.MPF_Move(desiredDistance, dt, false, true);
        if (Math.AbsFloat(desiredDistance) > 0.001)
            velocityF = velocityF * (actualDistance / desiredDistance);

        if (Math.AbsFloat(desiredDistance) > 0.001 && Math.AbsFloat(actualDistance) <= 0.0001)
        {
            m_DebugStallEvents++;
            Print(string.Format("%1Stall route=%2 desired=%3 actual=%4 velReq=%5 lock=%6 progress=%7 pathDist=%8",
                LOG_PREFIX,
                m_Route.Id,
                desiredDistance,
                actualDistance,
                m_CurrentSpeedMps * m_Direction,
                m_Platform.MPF_GetVelocityLock(),
                m_Platform.MPF_GetPathProgress(),
                m_Platform.MPF_GetPathDistance()));
        }

        m_Platform.MPF_SetVelocityF(velocityF);

        float newDistance = m_Platform.MPF_GetPathDistance();
        bool reachedStop = false;
        if (m_Direction > 0)
            reachedStop = newDistance >= (targetStopDistance - 0.001);
        else
            reachedStop = newDistance <= (targetStopDistance + 0.001);

        if (reachedStop)
        {
            m_Platform.MPF_SetDistanceAlongPath(targetStopDistance, 0);
            m_CurrentSpeedMps = 0;
            m_Platform.MPF_SetVelocityF(0);
            m_Progress = m_Platform.MPF_GetPathProgress();
            m_Platform.MPF_UpdateNetState();

            int reachedSlot = m_TargetStopSlot;
            int nextDirection = ComputeDirectionAfterReachedStop(reachedSlot);
            m_TargetStopSlot = ComputeNextTargetStopSlot(reachedSlot, nextDirection);
            BeginEndpointDwell(nextDirection);
            return;
        }

        m_Progress = m_Platform.MPF_GetPathProgress();
        m_Platform.MPF_UpdateNetState();
        m_Platform.MPF_StorePersistentState(m_Progress, m_Direction, m_Running, m_Dwelling, GetDwellRemainingMs());
    }

    void SimulatePhase2(float dt)
    {
        if (!m_Platform)
            return;

        if (!m_Running)
        {
            m_OverlapCallback.m_Contacts.Clear();
            return;
        }

        ResolveCollisions(m_Platform, dt);

        vector nowPos = m_Platform.GetPosition();
        int resolved = 0;
        foreach (Object other, MPF_ContactResult contact : m_OverlapCallback.m_Contacts)
            if (PlayerBase.Cast(other))
                resolved++;

        m_LastResolvedPlayers = resolved;
        m_OverlapCallback.m_Contacts.Clear();

        int now = GetGame().GetTime();
        if (now >= m_NextHeartbeatMs)
        {
            m_NextHeartbeatMs = now + 5000;
            Print(string.Format("%1Heartbeat pos=%2 progress=%3 pathDist=%4 vel=%5 dir=%6",
                LOG_PREFIX,
                nowPos.ToString(false),
                m_Progress,
                m_Platform.MPF_GetPathDistance(),
                m_Platform.MPF_GetVelocityF(),
                m_Direction));
            Print(string.Format("%1Heartbeat running=%2 dwelling=%3 route=%4 resolvedPassengers=%5",
                LOG_PREFIX,
                m_Running,
                m_Dwelling,
                m_Route.Id,
                m_LastResolvedPlayers));
            Print(string.Format("%1DebugA raw=%2 accepted=%3 candidates=%4 players=%5 rejectType=%6 rejectBounds=%7",
                LOG_PREFIX,
                m_OverlapCallback.m_DebugRawContacts,
                m_OverlapCallback.m_DebugAccepted,
                m_DebugCandidates,
                m_DebugPlayerCandidates,
                m_OverlapCallback.m_DebugRejectInvalidOrType,
                m_OverlapCallback.m_DebugRejectBounds));
            Print(string.Format("%1DebugB rejectSafeHeight=%2 rejectNoEntity=%3 impulses=%4",
                LOG_PREFIX,
                m_DebugRejectSafeHeight,
                m_DebugRejectNoEntity,
                m_DebugImpulseApplied));
            Print(string.Format("%1DebugC stalls=%2 velLocks=%3 contacts=%4",
                LOG_PREFIX,
                m_DebugStallEvents,
                m_DebugVelocityLocks,
                m_DebugRecentContacts));
        }
    }

    protected bool ResolveCollisions(MPF_MovingPlatformPart part, float dt)
    {
        if (!part || !part.MPF_IsMoving())
            return false;

        m_OverlapCallback.MPF_ResetDebugCounters();
        m_DebugCandidates = 0;
        m_DebugPlayerCandidates = 0;
        m_DebugRejectSafeHeight = 0;
        m_DebugRejectNoEntity = 0;
        m_DebugImpulseApplied = 0;
        m_DebugVelocityLocks = 0;
        if (m_DebugRecentContacts)
            m_DebugRecentContacts.Clear();

        vector tm[4];
        PhxInteractionLayers layers = PhxInteractionLayers.BUILDING | PhxInteractionLayers.CHARACTER | PhxInteractionLayers.VEHICLE | PhxInteractionLayers.AI | PhxInteractionLayers.AI_NO_COLLISION | PhxInteractionLayers.AI_COMPLEX;

        m_OverlapCallback.m_Platform = part;
        vector velocityOrigin = part.MPF_GetInitialPosition();
        m_OverlapCallback.m_PartMin = part.MPF_GetColliderMin();
        m_OverlapCallback.m_PartMax = part.MPF_GetColliderMax();
        m_OverlapCallback.m_VelocityOriginZLS = part.WorldToModel(velocityOrigin)[2];

        part.GetTransform(tm);
        vector extents = Vector(part.MPF_GetObjectWidth() * 0.5, part.MPF_GetObjectHeight() * 0.5, part.MPF_GetObjectLength() * 0.5);
        tm[3][1] = tm[3][1] + (part.MPF_GetObjectHeight() * 0.5);
        DayZPhysics.BoxOverlapBullet(tm, extents, layers, m_OverlapCallback);
        m_DebugCandidates = m_OverlapCallback.m_Contacts.Count();

        float playerSafeHeight = part.GetPosition()[1] + 0.5;

        float velocityF = part.MPF_GetVelocityF();
        float speedKph = Math.AbsFloat(velocityF) * 3.6;

        vector partDir = part.GetDirection().Normalized();
        vector v1 = partDir * velocityF;

        foreach (Object other, MPF_ContactResult contact : m_OverlapCallback.m_Contacts)
        {
            if (PlayerBase.Cast(other))
                m_DebugPlayerCandidates++;

            if (m_DebugRecentContacts && m_DebugRecentContacts.Count() < MPF_DEBUG_CONTACT_LOG_LIMIT)
            {
                string contactLabel = other.GetType();
                if (PlayerBase.Cast(other))
                    contactLabel = contactLabel + "[Player]";
                else if (Transport.Cast(other))
                    contactLabel = contactLabel + "[Transport]";
                else if (MPF_MovingPlatformPart.Cast(other))
                    contactLabel = contactLabel + "[Platform]";
                else if (DayZCreatureAI.Cast(other))
                    contactLabel = contactLabel + "[AI]";

                m_DebugRecentContacts.Insert(contactLabel);
            }

            vector v2;
            float invMass2;

            MPF_MovingPlatformPart otherPart = MPF_MovingPlatformPart.Cast(other);
            if (otherPart)
            {
                float otherVelocityF = otherPart.MPF_GetVelocityF();
                vector otherDir = otherPart.GetDirection().Normalized();
                v2 = otherDir * otherVelocityF;
                invMass2 = 1.0 / otherPart.GetTotalMass();
            }
            else
            {
                v2 = dBodyGetVelocityAt(other, contact.Position);
                invMass2 = dBodyComputeImpulseDenominator(other, contact.Position, contact.Normal);
            }

            float invMass1 = 1.0 / part.GetTotalMass();
            float denominator = invMass1 + invMass2;
            if (denominator <= 0)
                continue;

            float restitutionCoef = Math.Min(GetRestitutionCoef(part), GetRestitutionCoef(other));
            vector relativeVelocity = v1 - v2;
            float impulseMagnitude = (1.0 + restitutionCoef) * vector.Dot(relativeVelocity, contact.Normal) / denominator;
            vector impulse = contact.Normal * Math.AbsFloat(impulseMagnitude);

            float remainingResolve = contact.PenetrationDepth;
            bool impulseApplied;

            if (m_OverlapCallback.CanApplyImpulse(other))
            {
                if (otherPart)
                {
                    if (otherPart.MPF_ApplyImpulse(impulse))
                    {
                        impulseApplied = true;
                        remainingResolve -= Math.AbsFloat(otherPart.MPF_Move(contact.Normal * (remainingResolve * 0.5), 0, true));
                    }
                }
                else if (m_OverlapCallback.IsAnimatedBody(other))
                {
                    EntityAI otherEntityAi = EntityAI.Cast(other);

                    if (!otherEntityAi || (PlayerBase.Cast(other) && other.GetPosition()[1] > playerSafeHeight))
                    {
                        m_DebugRejectNoEntity++;
                        continue;
                    }

                    if (!otherEntityAi.m_TransportHitRegistered && speedKph > 2 && !PlayerBase.Cast(other))
                    {
                        otherEntityAi.m_TransportHitRegistered = true;
                        otherEntityAi.ProcessDirectDamage(DT_CUSTOM, part, "", "TransportHit", "0 0 0", velocityF);
                    }

                    continue;
                }
                else
                {
                    dBodyApplyImpulse(other, impulse);
                    impulseApplied = true;
                    m_DebugImpulseApplied++;
                }
            }

            if (!impulseApplied)
            {
                part.MPF_SetVelocityLock(vector.Dot(partDir, impulse));
                m_DebugVelocityLocks++;
                Print(string.Format("%1VelocityLock route=%2 other=%3 impulse=%4 lock=%5 penetration=%6 partVel=%7",
                    LOG_PREFIX,
                    m_Route.Id,
                    other.GetType(),
                    impulse.ToString(false),
                    vector.Dot(partDir, impulse),
                    contact.PenetrationDepth,
                    part.MPF_GetVelocityF()));
            }
            else
                m_DebugImpulseApplied++;

            part.MPF_ApplyImpulse(-impulse);
            part.MPF_Move(contact.Normal * -remainingResolve, 0, true);
        }

        return false;
    }

    protected float GetRestitutionCoef(Object object)
    {
        if (MPF_MovingPlatformPart.Cast(object) || Transport.Cast(object) || PlayerBase.Cast(object) || DayZCreatureAI.Cast(object))
            return 0.15;

        return 0.05;
    }
}
