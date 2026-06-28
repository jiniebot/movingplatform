void main()
{
    GetGame().GetWorld().SetDate(2026, 6, 27, 12, 0);

    CreateHive();
    GetHive().InitOffline();
}

Mission CreateCustomMission(string path)
{
    if (GetGame().IsServer())
        return new MissionServer();

    return new MissionGameplay();
}
