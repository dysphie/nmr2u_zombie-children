local STATS = {
    MeleeDamage_Basic = 10,
    MeleeDamage_Heavy = 10,
    MeleeDamage_Lunge = 40,
    MeleeRange_Basic = 100,
    AttackCooldown_Basic = 2.75,
    GrabActivationRange = 0,
    GrabTriggerRange = 0,
    InfectionChance = 0,
}

local function Strip(z)
    if not z:IsValid() then
        return
    end
    local l = z:Call("GetAttachedActors", true, true)
    for _, a in if type(l) == "table" and l[1] then l else { l } do
        if a and a.GetClass and string.find(a:GetClass(), "BP_Equipment_Helmet", 1, true) then
            a:Remove()
        end
    end
end

On("zombie_spawn", function(e)
    local z = e.zombie
    if RandomFloat(0, 100) >= GetSetting("Chance") then
        return
    end
    After(0.1, function()
        if not z:IsValid() or not z:IsAlive() or z.type == "crawler" then
            return
        end
        z:SetMaxHealth(30)
        z:SetHealth(30)
        for k, v in STATS do
            z:SetAttribute(k, v)
        end
        Strip(z)
        After(1, function()
            Strip(z)
        end)
    end)
end)
