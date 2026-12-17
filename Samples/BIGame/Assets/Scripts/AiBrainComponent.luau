local ARRIVAL_DISTANCE = 3
local WANDER_RADIUS = 20

local brain = {}

function brain:OnInit()
    self.target = getPosition(self.owner)
end

function brain:OnUpdate(dt)
    local position = getPosition(self.owner)
    if not position then
        return
    end

    if not self.target or vector.magnitude(position - self.target) < ARRIVAL_DISTANCE then
        local target = vector.create(math.random(-WANDER_RADIUS, WANDER_RADIUS),
            position.Y, math.random(-WANDER_RADIUS, WANDER_RADIUS))
        if setDestination(self.owner, target) then
            self.target = target
        end
    end

    local velocity = getNavVelocity(self.owner)
    if velocity then
        setInputVelocity(self.owner, velocity / math.max(1, vector.magnitude(velocity)))
    end
end

return brain
