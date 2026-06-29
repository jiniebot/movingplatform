modded class Hologram
{
    protected vector m_MPF_PositionBuffer;

    override void SetProjectionPosition(vector position)
    {
        if (!m_Projection.GetParent())
        {
            super.SetProjectionPosition(position);
            return;
        }

        if (IsFloating())
            m_MPF_PositionBuffer = SetOnGround(position);
        else
            m_MPF_PositionBuffer = position;
    }

    override void SetProjectionOrientation(vector orientation)
    {
        Object parent = Object.Cast(m_Projection.GetParent());
        if (!parent)
        {
            super.SetProjectionOrientation(orientation);
            return;
        }

        vector projectionTM[4];
        orientation.RotationMatrixFromAngles(projectionTM);
        projectionTM[3] = m_MPF_PositionBuffer;

        vector tmParent[4];
        parent.GetTransform(tmParent);

        vector tmLocal[4];
        Math3D.MatrixInvMultiply4(tmParent, projectionTM, tmLocal);
        m_Projection.SetTransform(tmLocal);
        m_Projection.Update();
    }
}
