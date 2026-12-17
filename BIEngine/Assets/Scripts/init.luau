local modules = {}
local loading = {}

function require(name)
    assert(type(name) == "string" and name:match("^[%w_%.]+$"), "expected dotted module name")
    if modules[name] then
        return modules[name]
    end
    assert(not loading[name], "circular require: " .. name)
    loading[name] = true
    local ok, result = pcall(loadModule, name)
    loading[name] = nil
    assert(ok, result)
    modules[name] = result
    return result
end

Signal = {}

function Signal.new()
    local listeners = {}
    local signal = {}

    function signal:Connect(callback)
        local connection = {}
        function connection:Disconnect()
            listeners[self] = nil
        end
        listeners[connection] = callback
        return connection
    end

    function signal:Once(callback)
        local connection
        connection = self:Connect(function(...)
            connection:Disconnect()
            callback(...)
        end)
        return connection
    end

    function signal:Fire(...)
        for connection, callback in table.clone(listeners) do
            if listeners[connection] then
                callback(...)
            end
        end
    end

    return signal
end

local now = 0
local pending = {}
task = {}

local function resume(thread, ...)
    local ok, message = coroutine.resume(thread, ...)
    if not ok then
        print("Luau task failed:", message)
    end
    return thread
end

function task.spawn(callback, ...)
    return resume(coroutine.create(callback), ...)
end

function task.wait(seconds)
    local thread = coroutine.running()
    assert(thread, "task.wait requires task.spawn or task.delay")
    pending[thread] = now + (seconds or 0)
    local start = now
    coroutine.yield()
    return now - start
end

function task.delay(seconds, callback, ...)
    return task.spawn(function(...)
        task.wait(seconds)
        callback(...)
    end, ...)
end

function task.cancel(thread)
    pending[thread] = nil
    coroutine.close(thread)
end

function updateTasks(dt)
    now += dt
    local ready = {}
    for thread, deadline in pending do
        if deadline <= now then
            table.insert(ready, thread)
        end
    end
    for _, thread in ready do
        if pending[thread] then
            pending[thread] = nil
            resume(thread)
        end
    end
end
