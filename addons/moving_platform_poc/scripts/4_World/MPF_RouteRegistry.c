enum MPF_PathNodeType
{
    MPF_NODE_STOP = 0,
    MPF_NODE_TOWER = 1
}

class MPF_AuthoringNode
{
    string GroupId;
    int Order;
    int NodeType;
    vector Position;
    int DwellDurationMs;
}

class MPF_GroupedAuthoringPath
{
    string GroupId;
    ref array<ref MPF_AuthoringNode> Nodes = new array<ref MPF_AuthoringNode>();
}

class MPF_RouteRegistry
{
    protected static ref array<ref MPF_RouteDefinition> s_Routes;

    protected static void MPF_InsertNodeSorted(array<ref MPF_AuthoringNode> nodes, MPF_AuthoringNode node)
    {
        int insertAt = nodes.Count();
        for (int i = 0; i < nodes.Count(); i++)
        {
            if (node.Order < nodes[i].Order)
            {
                insertAt = i;
                break;
            }
        }

        nodes.InsertAt(node, insertAt);
    }

    protected static MPF_GroupedAuthoringPath MPF_GetOrCreateGroupedPath(map<string, ref MPF_GroupedAuthoringPath> grouped, string groupId)
    {
        MPF_GroupedAuthoringPath path;
        if (grouped.Find(groupId, path))
            return path;

        path = new MPF_GroupedAuthoringPath();
        path.GroupId = groupId;
        grouped.Set(groupId, path);
        return path;
    }

    protected static void MPF_AddStop(array<ref MPF_AuthoringNode> nodes, string groupId, int order, vector position, int dwellDurationMs = 20000)
    {
        MPF_AuthoringNode node = new MPF_AuthoringNode();
        node.GroupId = groupId;
        node.Order = order;
        node.NodeType = MPF_PathNodeType.MPF_NODE_STOP;
        node.Position = position;
        node.DwellDurationMs = dwellDurationMs;
        nodes.Insert(node);
    }

    protected static void MPF_AddTower(array<ref MPF_AuthoringNode> nodes, string groupId, int order, vector position)
    {
        MPF_AuthoringNode node = new MPF_AuthoringNode();
        node.GroupId = groupId;
        node.Order = order;
        node.NodeType = MPF_PathNodeType.MPF_NODE_TOWER;
        node.Position = position;
        node.DwellDurationMs = 0;
        nodes.Insert(node);
    }

    protected static void MPF_BuildAuthoringNodes(out array<ref MPF_AuthoringNode> nodes)
    {
        nodes = new array<ref MPF_AuthoringNode>();

        MPF_AddStop(nodes, "gondola_main", 10, "4603.4 353 9566.1", 20000);
        MPF_AddTower(nodes, "gondola_main", 20, "4576 360 9617");
        MPF_AddStop(nodes, "gondola_main", 30, "4547 353 9606", 10000);
        MPF_AddTower(nodes, "gondola_main", 40, "4331 370 10459");
        MPF_AddTower(nodes, "gondola_main", 50, "4547 360 10587");
        MPF_AddStop(nodes, "gondola_main", 60, "4569.3 364.4 10849.1", 20000);

        MPF_AddStop(nodes, "gondola_example_poly", 10, "4250 337.8 10580", 15000);
        MPF_AddTower(nodes, "gondola_example_poly", 20, "4254.2 337.8 10576.8");
        MPF_AddTower(nodes, "gondola_example_poly", 30, "4259.4 337.8 10578.6");
        MPF_AddStop(nodes, "gondola_example_poly", 40, "4262.1 337.8 10572.8", 12000);
        MPF_AddStop(nodes, "gondola_example_poly", 50, "4258.4 337.8 10568.1", 15000);
    }

    protected static void MPF_EnsureBuilt()
    {
        if (s_Routes)
            return;

        s_Routes = new array<ref MPF_RouteDefinition>();

        ref array<ref MPF_AuthoringNode> authoringNodes;
        MPF_BuildAuthoringNodes(authoringNodes);
        if (!authoringNodes || authoringNodes.Count() == 0)
            return;

        ref map<string, ref MPF_GroupedAuthoringPath> grouped = new map<string, ref MPF_GroupedAuthoringPath>();
        for (int nodeIndex = 0; nodeIndex < authoringNodes.Count(); nodeIndex++)
        {
            MPF_AuthoringNode authoringNode = authoringNodes[nodeIndex];
            if (!authoringNode || !authoringNode.GroupId || authoringNode.GroupId == "")
                continue;

            MPF_GroupedAuthoringPath groupPath = MPF_GetOrCreateGroupedPath(grouped, authoringNode.GroupId);
            if (!groupPath || !groupPath.Nodes)
                continue;

            MPF_InsertNodeSorted(groupPath.Nodes, authoringNode);
        }

        ref array<string> sortedGroupIds = new array<string>();
        foreach (string unsortedGroupId, MPF_GroupedAuthoringPath unusedGroupedPath : grouped)
            sortedGroupIds.Insert(unsortedGroupId);

        sortedGroupIds.Sort();

        foreach (string groupId : sortedGroupIds)
        {
            MPF_GroupedAuthoringPath groupedPath;
            if (!grouped.Find(groupId, groupedPath))
                continue;

            if (!groupedPath || groupedPath.Nodes.Count() < 2)
                continue;

            MPF_RouteDefinition route = new MPF_RouteDefinition();
            route.Id = groupId;
            route.MaxSpeedMps = 0.65;
            route.RampUpMps2 = 0.25;
            route.RampDownMps2 = 0.35;
            route.TurnRateDegPerSec = 45.0;
            route.DwellDurationMs = 15000;

            if (route.Id == "gondola_main")
                route.MaxSpeedMps = 5.0;

            int pointIndex = 0;
            foreach (MPF_AuthoringNode sortedNode : groupedPath.Nodes)
            {
                route.Points.Insert(sortedNode.Position);
                if (sortedNode.NodeType == MPF_PathNodeType.MPF_NODE_STOP)
                {
                    route.StopPointIndices.Insert(pointIndex);
                    if (sortedNode.DwellDurationMs > 0)
                        route.DwellDurationMs = sortedNode.DwellDurationMs;
                }

                pointIndex++;
            }

            if (route.StopPointIndices.Count() >= 2)
                s_Routes.Insert(route);
        }
    }

    static array<ref MPF_RouteDefinition> MPF_GetRoutes()
    {
        MPF_EnsureBuilt();
        return s_Routes;
    }

    static MPF_RouteDefinition MPF_GetRouteByIndex(int routeIndex)
    {
        MPF_EnsureBuilt();
        if (!s_Routes || routeIndex < 0 || routeIndex >= s_Routes.Count())
            return null;

        return s_Routes[routeIndex];
    }

    static int MPF_FindRouteIndexById(string routeId)
    {
        MPF_EnsureBuilt();
        if (!s_Routes || routeId == string.Empty)
            return -1;

        for (int i = 0; i < s_Routes.Count(); i++)
        {
            if (s_Routes[i] && s_Routes[i].Id == routeId)
                return i;
        }

        return -1;
    }
}
