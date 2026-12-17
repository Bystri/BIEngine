local melee = {}

function melee:Attack()
    requestMeleeAttack(self.owner)
end

return melee
