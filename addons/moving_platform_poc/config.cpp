#define _ARMA_

class CfgPatches
{
    class MovingPlatformPOC
    {
        requiredAddons[] = {"DZ_Data", "DZ_Scripts"};
    };
};

class CfgVehicles
{
    class HouseNoDestruct;
    class MPF_MovingPlatformPart: HouseNoDestruct
    {
        scope = 2;
        displayName = "MPF Moving Platform Part";
        model = "\DZ\structures\industrial\containers\container_1bo.p3d";
        storageCategory = 4;
        liquidContainerType = 0;
        animPhysDetachSpeed = 5;
        class DamageSystem
        {
            class GlobalHealth
            {
                class Health
                {
                    hitpoints = 100000;
                };
            };
            class GlobalArmor
            {
                class Projectile { class Health { damage = 0; }; class Blood { damage = 0; }; class Shock { damage = 0; }; };
                class Melee     { class Health { damage = 0; }; class Blood { damage = 0; }; class Shock { damage = 0; }; };
            };
        };
    };
};

class CfgMods
{
    class MovingPlatformPOC
    {
        type = "mod";
        dependencies[] = {"Game", "World", "Mission"};

        class defs
        {
            class worldScriptModule
            {
                value = "";
                files[] =
                {
                    "y/movingplatformpoc/addons/moving_platform_poc/scripts/4_World"
                };
            };

            class missionScriptModule
            {
                value = "";
                files[] =
                {
                    "y/movingplatformpoc/addons/moving_platform_poc/scripts/5_Mission"
                };
            };
        };
    };
};
