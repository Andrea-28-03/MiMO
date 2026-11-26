-- mimo:name Melodic Scale Quantizer
-- mimo:author MiMO Studio
-- mimo:license MIT
-- mimo:mode midi_fx

local lastQuantizedNote = -1

function on_init()
    mimo.param(1, "Scala",   0.50, 0, 5)   -- 0..5 (Chrom, Maj, Min, Pent, Dor, Hira)
    mimo.param(2, "Tonica",  0.00, 0, 11)  -- C..B
    mimo.param(3, "Registro",0.50, 0, 1)   -- Ottava base su CV
    mimo.param(4, "Gate",    0.65, 0.1, 1) -- Durata & soglia CV
end

local function current_scale_and_root()
    local scaleId = math.floor(mimo.get_param(1) * 5.0 + 0.5)
    local root = math.floor(mimo.get_param(2) * 11.0 + 0.5)
    return scaleId, root
end

function on_note(midiNote, velocity, isNoteOn)
    if not isNoteOn or velocity <= 0.0 then return end
    local scaleId, root = current_scale_and_root()
    local durMs = 120 + math.floor(mimo.get_param(4) * 480)
    local qNote = mimo.scale_quantize(midiNote, root, scaleId)
    mimo.note(qNote, velocity, durMs)
    mimo.cv(1, qNote / 127.0)
end

function on_cv(value01)
    local scaleId, root = current_scale_and_root()
    local baseOctave = 36 + math.floor(mimo.get_param(3) * 3.0 + 0.5) * 12
    local rawNote = baseOctave + math.floor(value01 * 24.0 + 0.5)
    local qNote = mimo.scale_quantize(rawNote, root, scaleId)
    if qNote ~= lastQuantizedNote then
        lastQuantizedNote = qNote
        local durMs = 140 + math.floor(mimo.get_param(4) * 380)
        mimo.note(qNote, 0.78, durMs)
        mimo.cv(1, qNote / 127.0)
    end
end
