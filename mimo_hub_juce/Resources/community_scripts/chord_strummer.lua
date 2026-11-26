-- mimo:name Chord Strummer & Humanizer
-- mimo:author MiMO Studio
-- mimo:license MIT
-- mimo:mode midi_fx

local strumDir = 1
local chordOffsets = { 0, 4, 7, 11 }

function on_init()
    mimo.param(1, "Ampiezza", 0.45, 0, 1)  -- numero note accordo / inversione
    mimo.param(2, "Vel.Base", 0.75, 0.1, 1.0)
    mimo.param(3, "Ottava",   0.50, -1, 1)
    mimo.param(4, "Altezza",  0.35, 0, 1)  -- variazione dinamica
end

function on_note(midiNote, velocity, isNoteOn)
    if not isNoteOn or velocity <= 0.0 then
        return
    end

    local spread = mimo.get_param(1)
    local baseVel = 0.25 + mimo.get_param(2) * 0.75
    local octShift = math.floor((mimo.get_param(3) - 0.5) * 2.0 + 0.5) * 12
    local bright = mimo.get_param(4)

    local noteCount = spread > 0.65 and 4 or (spread > 0.30 and 3 or 2)
    local root = math.max(24, math.min(96, midiNote + octShift))

    for i = 1, noteCount do
        local idx = (strumDir > 0) and i or (noteCount - i + 1)
        local n = math.max(0, math.min(127, root + chordOffsets[idx]))
        local v = math.min(1.0, (velocity * 0.5 + baseVel * 0.5) * (0.82 + bright * 0.18 * (i / noteCount)))
        mimo.note(n, v, 240 + i * 35)
    end

    strumDir = -strumDir
    mimo.cv(1, math.min(1.0, velocity))
end

function on_trigger(velocity, voiceIndex)
    on_note(60, velocity, true)
end
