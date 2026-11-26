-- mimo:name Euclidean Trigger Sequencer
-- mimo:author MiMO Studio
-- mimo:license MIT
-- mimo:mode sequencer

local steps = 16
local hits = 5
local rotation = 0
local accentVel = 0.92

function on_init()
    mimo.param(1, "Passi", 0.50, 4, 16)      -- 4..16 steps (default ~10..16)
    mimo.param(2, "Colpi", 0.31, 1, 16)      -- 1..16 hits
    mimo.param(3, "Ruota", 0.00, 0, 15)      -- 0..15 rotation
    mimo.param(4, "Dinam.", 0.85, 0.2, 1.0)  -- velocity accent
end

local function is_euclid_hit(stepIdx, k, n, rot)
    if n <= 0 or k <= 0 then return false end
    if k >= n then return true end
    local shifted = (stepIdx + rot) % n
    local prev = math.floor(((shifted - 1 + n) % n) * k / n)
    local curr = math.floor(shifted * k / n)
    return curr ~= prev or shifted == 0
end

function on_tick(stepIndex, beatPos, dtSeconds)
    local n = math.max(2, math.floor(4 + mimo.get_param(1) * 12 + 0.5))
    local k = math.min(n, math.max(1, math.floor(1 + mimo.get_param(2) * (n - 1) + 0.5)))
    local rot = math.floor(mimo.get_param(3) * (n - 1) + 0.5)
    local vel = 0.25 + mimo.get_param(4) * 0.75

    local s = stepIndex % n
    if is_euclid_hit(s, k, n, rot) then
        local isAccent = (s == 0)
        local finalVel = isAccent and math.min(1.0, vel * 1.15) or vel * 0.78
        mimo.trigger(1, finalVel)
        mimo.cv(1, finalVel)
    else
        mimo.cv(1, 0.05)
    end
end
