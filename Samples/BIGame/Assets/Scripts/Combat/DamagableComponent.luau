local damageable = {}

function damageable:GotDamage()
    self:OnDying()
end

function damageable:OnDying()
    destroyActor(self.owner)
end

return damageable
