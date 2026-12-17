local manager = { commands = {} }

function manager:ExecuteCommand(command)
    table.insert(self.commands, command)
end

function manager:OnUpdate(dt)
    for index = #self.commands, 1, -1 do
        local command = self.commands[index]
        if command:OnUpdate(dt) then
            table.remove(self.commands, index)
        end
    end
end

return manager
