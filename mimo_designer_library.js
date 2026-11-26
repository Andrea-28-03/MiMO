// =============================================================================
// MiMO Studio — Libreria & Visualizzatore 1:1 fedele a mimo_hub_juce (v5)
// Origine coordinate unificata (0,0) = angolo top-left del nodo CanvasNode.
// Dimensioni W × H, controlli e pin su tutti e 4 i lati (Left/Right/Top/Bottom)
// estratti direttamente da PresetCatalog.cpp, CanvasGraph.cpp,
// CanvasStage14Modules.cpp e CanvasGraphEditor.cpp.
// =============================================================================
(function () {
  const LS_KEY = 'mimo_component_library_v8_buddy_math';

  const CATEGORIES = [
    { key: 'MODULI',    headerBg: '#4F647B', label: 'MODULI' },
    { key: 'STRUMENTI', headerBg: '#B8433E', label: 'STRUMENTI' },
    { key: 'EFFETTI',   headerBg: '#3B7A6B', label: 'EFFETTI' },
    { key: 'BUDDY',     headerBg: '#9A6644', label: 'BUDDY' }
  ];

  // Palette Micro-DSP ufficiale da PresetCatalog::getMicroDspPaletteBlocks()
  const MICRO_DSP_PALETTE = [
    { id: 'pal-osc',   label: 'Oscillatore PolyBLEP',       faustCode: 'Genera forme d\'onda (Saw/Square/Sin) prive di aliasing', colour: '#D67248',
      params: [{ key: 'pitch', label: 'Freq / Pitch', valueText: '0.0 st', norm: 0.5, isExposed: true }, { key: 'wave', label: 'Forma Onda', valueText: 'Sin', norm: 0.0, isExposed: false }] },
    { id: 'pal-noise', label: 'Generatore Noise / Crackle', faustCode: 'Sorgente di rumore bianco/rosa per soffi e percussioni', colour: '#C88B4B',
      params: [{ key: 'tone', label: 'Colore', valueText: '4000 Hz', norm: 0.55, isExposed: false }] },
    { id: 'pal-svf',   label: 'Filtro Risonante SVF ZDF',   faustCode: 'Scolpisce il timbro tagliando le frequenze alte/basse',  colour: '#3B7A6B',
      params: [{ key: 'cutoff', label: 'Cutoff', valueText: '2400 Hz', norm: 0.62, isExposed: true }, { key: 'res', label: 'Risonanza', valueText: '1.5', norm: 0.25, isExposed: true }] },
    { id: 'pal-env',   label: 'Inviluppo ADSR & VCA',       faustCode: 'Modella il volume della nota dall\'attacco al rilascio', colour: '#569985',
      params: [{ key: 'vol', label: 'Volume', valueText: '1.00', norm: 0.67, isExposed: true }, { key: 'decay', label: 'Decay', valueText: '0.80 s', norm: 0.35, isExposed: true }] },
    { id: 'pal-sat',   label: 'Saturatore Tape Tanh',       faustCode: 'Riscalda il suono con compressione e distorsione a nastro', colour: '#B8433E',
      params: [{ key: 'drive', label: 'Drive', valueText: '9.0 dB', norm: 0.30, isExposed: true }] },
    { id: 'pal-dly',   label: 'Micro Delay / Comb',         faustCode: 'Crea echi ravvicinati o risonanze metalliche Karplus',   colour: '#78B8A0',
      params: [{ key: 'time', label: 'Delay', valueText: '120 ms', norm: 0.30, isExposed: false }, { key: 'fb', label: 'Feedback', valueText: '40 %', norm: 0.42, isExposed: false }] },
    { id: 'pal-lfo',   label: 'Micro LFO Modulatore',       faustCode: 'Oscillatore lento per muovere automaticamente i parametri', colour: '#9A6644',
      params: [{ key: 'rate', label: 'Rate LFO', valueText: '2.0 Hz', norm: 0.25, isExposed: false }, { key: 'depth', label: 'Depth CV', valueText: '50 %', norm: 0.50, isExposed: false }] }
  ];

  // ---------------------------------------------------------------------------
  // Costruttori 1:1 fedeli a CanvasGeometry & CanvasGraph.cpp
  // ---------------------------------------------------------------------------
  let uid = 0;
  function el(type, x, y, w, h, label, note, extra) {
    return Object.assign({
      id: `el_hub_${++uid}`,
      type, x: Math.round(x), y: Math.round(y), w: Math.round(w), h: Math.round(h),
      label, actionNote: note || '',
      fillColor: type === 'shape_circle' ? '#FFFFFF' : (type === 'shape_rect' ? 'rgba(255,255,255,0.45)' : 'transparent'),
      strokeColor: '#1F1A17', strokeWidth: 1.8, borderRadius: type === 'shape_circle' ? 50 : 6,
      fontSize: 10, textColor: '#1F1A17'
    }, extra || {});
  }

  function jack(dir, kind, label, posCoord, note, linkedId, extra) {
    const map = {
      trig:  ['diamond',  'red',    '#FF7A18'],
      audio: ['circle',   'white',  '#FCFAF2'],
      inst:  ['circle',   'red',    '#E76F6F'],
      midi:  ['pentagon', 'lilac',  '#CCA8F9'],
      cv:    ['tri',      'yellow', '#F5CB58'],
      mod:   ['tri',      'yellow', '#F5CB58'],
      sync:  ['square',   'ochre',  '#F5CB58'],
      plug:  ['plug',     'ink',    '#1F1A17']
    };
    const [shape, color, defHex] = map[kind] || ['circle', 'white', '#FCFAF2'];
    const ex = extra || {};
    const side = ex.side || (dir === 'in' ? 'left' : 'right');
    const isVertEdge = (side === 'top' || side === 'bottom');
    const xVal = (ex.x !== undefined) ? Math.round(ex.x) : (isVertEdge ? Math.round(posCoord) : (side === 'left' ? 0 : 0));
    const yVal = (ex.y !== undefined) ? Math.round(ex.y) : (!isVertEdge ? Math.round(posCoord) : (side === 'top' ? 0 : 0));
    return {
      id: `j_hub_${++uid}`,
      dir,
      side,
      shape,
      color,
      colorHex: ex.colorHex || defHex,
      edgeTag: ex.edgeTag || '',
      label,
      x: xVal,
      y: yVal,
      linkedId: linkedId || null,
      note: note || '',
      _featKey: ex._featKey
    };
  }

  // Esatta geometria CanvasGeometry::collectCanvasKnobs(nodes)
  function hubKnobs(params, totalWidth, marginL, marginR, yPos, colorHex, opts) {
    const availW = totalWidth - marginL - marginR;
    const slotW = availW / Math.max(1, params.length);
    const knobH = (opts && opts.knobH) ? opts.knobH : 84;
    const isDark = !!(opts && opts.darkMode);
    const smallCap = params.length >= 6 || !!(opts && opts.compact);
    return params.map((p, i) => el(
      p.key === 'mod_wheel' ? 'mod_wheel' : (((i === 0 || p.key === 'pitch_bend') && !smallCap && !(opts && opts.uniformMd)) ? 'knob_lg' : (smallCap ? 'knob_sm' : 'knob_md')),
      Math.round(marginL + i * slotW),
      Math.round(yPos),
      Math.max(40, Math.round(slotW)),
      knobH,
      p.label,
      p.note || (p.key === 'mod_wheel' ? 'Modulation Wheel (CC #1 / CV Mod / Drag verticale)' : (i === 0 ? 'Parametro principale a sinistra' : `Controlla ${p.label} (${p.valueText})`)),
      { valueText: p.valueText, norm: p.norm, accentColor: p.key === 'mod_wheel' ? '#F5CB58' : (p.accentColor || colorHex), darkMode: isDark, _paramKey: p.key }
    ));
  }

  // Esatta geometria CanvasGeometry::collectAllPins() per i triangoli CV param:* sul bordo inferiore
  function knobParamPins(params, totalWidth, totalHeight, marginL, marginR, blockPrefix) {
    const availW = totalWidth - marginL - marginR;
    const slotW = availW / Math.max(1, params.length);
    const bId = blockPrefix || 'direct';
    return params.map((p, i) => {
      const cx = Math.round(marginL + (i + 0.5) * slotW);
      const key = p.key || ('p' + i);
      const pinHex = (key === 'bank') ? '#68BBF8' : ((key === 'program' || key === 'mod_wheel' || key === 'pitch_bend') ? '#F5CB58' : '#A09B91');
      const pinId = `param:${bId}.${key}`;
      return jack('in', 'cv', `${pinId} (${p.label})`, cx, `Ingresso CV su ${p.label}`, null, {
        side: 'bottom', x: cx, y: totalHeight, colorHex: pinHex
      });
    });
  }

  function comp(cfg) {
    return {
      id: cfg.id,
      category: cfg.category,
      subfolder: cfg.subfolder || '',
      isDrumSingleVoice: !!cfg.isDrumSingleVoice,
      isVision: !!cfg.isVision,
      showVu: cfg.showVu,
      hideTabBtn: !!cfg.hideTabBtn,
      name: cfg.name,
      sidebarTitle: cfg.sidebarTitle || cfg.name,
      subtitle: cfg.subtitle || '',
      hint: cfg.hint || cfg.subtitle || '',
      nodeType: cfg.nodeType || 'InstrumentNode',
      portBadge: cfg.portBadge || '',
      colorHex: cfg.colorHex || '#C95A42',
      colorName: cfg.colorName || cfg.colorHex,
      faceplateWidth: cfg.width || 295,
      faceplateHeight: cfg.height || 195,
      moduleFunctionNote: cfg.moduleFunctionNote || '',
      innerBlocks: cfg.innerBlocks || [],
      elements: cfg.elements || [],
      rimJacks: cfg.rimJacks || []
    };
  }

  // Pin canonici Strumento standard (CanvasGraph.cpp 1112..1124 + 1169..1195)
  function stdInstJacks(W, H, params, marginL, marginR, opts) {
    const w = W || 295, h = H || 195;
    const mL = (marginL !== undefined) ? marginL : 36;
    const mR = (marginR !== undefined) ? marginR : 18;
    const base = [
      jack('in',  'inst',  'inst:in (Da Modulo)', 24, 'Riceve connessione hardware dal pallino rosso inst:out', null, { side: 'left', y: 24, colorHex: '#FF7575' }),
      jack('in',  'trig',  'trigger:in (TRIG)',   52, 'Trigger percussivo / gate nota', null, { side: 'left', y: 52, colorHex: '#FF7A18' }),
      jack('in',  'midi',  'midi:in (MIDI)',      80, 'Note e accordi MIDI in ingresso', null, { side: 'left', y: 80, colorHex: '#CCA8F9' }),
      jack('out', 'audio', 'audio:out (OUT)',     24, 'Uscita audio stereo strumento', null, { side: 'right', x: w, y: 24, colorHex: '#FCFAF2' })
    ];
    return params && params.length ? [...base, ...knobParamPins(params, w, h, mL, mR, (opts && opts.blockPrefix) || 'direct')] : base;
  }

  // Pin canonici NestedEffect standard (CanvasGraph.cpp 675..691 + 1169..1195)
  function stdFxJacks(W, H, params, marginL, marginR, opts) {
    const w = W || 265, h = H || 195;
    const mL = (marginL !== undefined) ? marginL : 10;
    const mR = (marginR !== undefined) ? marginR : 10;
    const leftPins = [
      jack('in', 'audio', 'audio:in (IN)', 32, 'Ingresso audio stereo da processare', null, { side: 'left', y: 32, colorHex: '#FCFAF2' })
    ];
    if (opts && opts.hasBpm) {
      leftPins.push(jack('in', 'sync', 'sync:bpm (BPM Sync)', 60, 'Sincronia BPM da Master/Clock', null, { side: 'left', y: 60, colorHex: '#F5CB58' }));
    }
    if (opts && opts.isVst3) {
      leftPins.push(jack('in', 'midi', 'midi:in (MIDI)', 64, 'Ingresso MIDI per sidechain/effetti controllati', null, { side: 'left', y: 64, colorHex: '#CCA8F9' }));
    }
    const rightPins = [
      jack('out', 'audio', 'audio:out (OUT)', 32, 'Uscita audio stereo processata', null, { side: 'right', x: w, y: 32, colorHex: '#FCFAF2' })
    ];
    const botPins = (params && params.length) ? knobParamPins(params, w, h, mL, mR, 'direct') : [];
    return [...leftPins, ...rightPins, ...botPins];
  }

  // Calcolatore esatto 1:1 dei moduli Vision AI (CanvasGraphEditor.cpp + CanvasGraph::getNodeCalculatedHeight + collectAllPins)
  function buildVisionModule(cfg) {
    const W = 255;
    let curY = 180; // CanvasNode::kVisionOutputsTopOffset
    const elems = [
      el('hub_cam_view', 12, 46, 231, 104, cfg.camLabel, 'Feed webcam / scheletro 3D in tempo reale', { overlayKind: cfg.overlayKind }),
      el('lcd', 12, 154, 145, 19, cfg.infoLabel, 'Stato FPS / Rilevamento Vision'),
      el('btn_action', 161, 154, 82, 19, 'ESPANDI FULL', 'Espande tutte le uscite', { fillColor: '#5FB7D4' })
    ];
    const jacks = [
      jack('out', 'audio', 'audio:out (Top Plug)', 29, 'Connettore superiore verso MiMO Core (P2)', null, { side: 'top', x: 29, y: 0, colorHex: '#FCFAF2' }),
      jack('out', 'inst',  'inst:out (Strumenti)', 17, 'Collega l\'intera analisi Vision a uno strumento', null, { side: 'right', x: W, y: 17, colorHex: '#FF7575' })
    ];

    cfg.groups.forEach(g => {
      const topCenterY = curY + 12;
      curY += 26;
      const totalCount = g.subgroups
        ? g.subgroups.reduce((s, sg) => s + sg.items.length, 0)
        : (g.items ? g.items.length : 0);

      elems.push(el('hub_group_hdr', 12, topCenterY - 12, 231, 24, g.name, `Gruppo uscite ${g.name}`, {
        isOpen: !!g.expanded,
        countText: `(${totalCount})`,
        strokeColor: cfg.colorHex
      }));

      if (g.instPinId) {
        jacks.push(jack('out', 'inst', `${g.instPinId} (${g.name})`, topCenterY, `Collega solo ${g.name} a uno strumento`, null, {
          side: 'right', x: W, y: topCenterY, colorHex: '#FF7575'
        }));
      }

      if (g.subgroups && g.expanded) {
        g.subgroups.forEach(sg => {
          const subCenterY = curY + 11;
          curY += 23;
          elems.push(el('hub_sub_hdr', 20, subCenterY - 11, 223, 21, sg.name, `Sottogruppo ${sg.name}`, {
            isOpen: !!sg.expanded,
            countText: `(${sg.items.length})`
          }));
          if (sg.expanded) {
            sg.items.forEach(it => {
              const rowCenterY = curY + 11;
              elems.push(el('hub_out_row', 28, curY, 215, 22, it.label, it.hint || '', {
                accentColor: it.colorHex,
                hintText: it.hint || ''
              }));
              jacks.push(jack('out', it.trig ? 'trig' : 'cv', `${it.pinId} (${it.label})`, rowCenterY, it.label, null, {
                side: 'right', x: W, y: rowCenterY, colorHex: it.trig ? '#FF7A18' : it.colorHex
              }));
              curY += 24;
            });
          }
        });
      } else if (g.items && g.expanded) {
        g.items.forEach(it => {
          const rowCenterY = curY + 11;
          elems.push(el('hub_out_row', 20, curY, 223, 22, it.label, it.hint || '', {
            accentColor: it.colorHex,
            hintText: it.hint || ''
          }));
          jacks.push(jack('out', it.trig ? 'trig' : 'cv', `${it.pinId} (${it.label})`, rowCenterY, it.label, null, {
            side: 'right', x: W, y: rowCenterY, colorHex: it.trig ? '#FF7A18' : it.colorHex
          }));
          curY += 24;
        });
      }
      curY += 4;
    });

    elems.push(el('hub_combo', 12, curY + 2, 231, 22, 'Cam: Webcam Integrata / QR AI', 'Seleziona sorgente video o QR Smartphone'));
    curY += 34 + 8;
    const H = Math.max(240, curY);

    return comp({
      id: cfg.id,
      category: 'MODULI',
      subfolder: cfg.subfolder || 'Vision AI',
      isVision: true,
      showVu: false,
      hideTabBtn: true,
      name: cfg.name,
      sidebarTitle: cfg.sidebarTitle || cfg.name,
      subtitle: cfg.subtitle,
      hint: cfg.hint || cfg.subtitle,
      nodeType: 'HardwareModule',
      colorHex: cfg.colorHex,
      width: W,
      height: H,
      moduleFunctionNote: cfg.note,
      elements: elems,
      rimJacks: jacks
    });
  }

  // Helper rapido Effetto 1:1 C++ (CanvasGraph::createFxNodeFromCatalog + PresetCatalog)
  function fxCard(id, subfolder, name, subtitle, hint, colorHex, blocks, opts) {
    const exposed = [];
    blocks.forEach(b => (b.params || []).forEach(p => { if (p.isExposed) exposed.push(p); }));
    const numKnobs = Math.max(1, exposed.length);
    const W = Math.max(265, 24 + numKnobs * 62);
    const H = 195;
    return comp({
      id,
      category: 'EFFETTI',
      subfolder,
      nodeType: 'NestedEffect',
      showVu: true,
      name,
      sidebarTitle: name,
      subtitle,
      hint,
      colorHex,
      width: W,
      height: H,
      moduleFunctionNote: `${hint}. Controlli esposti allineati 1:1 alle manopole canvas e pin param:direct.* sul bordo inferiore.`,
      innerBlocks: blocks,
      elements: hubKnobs(exposed, W, 10, 10, 62, colorHex, { knobH: 88 }),
      rimJacks: stdFxJacks(W, H, exposed, 10, 10, opts)
    });
  }

  // ---------------------------------------------------------------------------
  // LIBRERIA COMPLETA 1:1 CON MIMO HUB
  // ---------------------------------------------------------------------------
  function defaultLibrary() {
    uid = 0;

    // 1. Voci Singole Percussioni (8 moduli espandibili sotto Kit Percussioni Analogico)
    const drumVoiceDefs = [
      { id: 'drum-voice-kick808',       name: '808 Sub Kick',         hint: 'Boom analogico 808 con Pitch Sweep & Punch',      col: '#B8433E' },
      { id: 'drum-voice-kick-acoustic', name: 'Acoustic Studio Kick', hint: 'Grancassa calda da studio con attacco naturale',  col: '#C24E48' },
      { id: 'drum-voice-snare',         name: 'Analog Snare',         hint: 'Corpo membranofonico + cordiera metallica ZDF',   col: '#CC5952' },
      { id: 'drum-voice-clap',          name: 'Stereo 808 Clap',      hint: 'Battito di mani multi-burst con riverbero corto', col: '#D6645C' },
      { id: 'drum-voice-hihat',         name: 'Metallic Hi-Hat',      hint: 'Matrice a 6 oscillatori inarmonici + filtro HPF', col: '#DF7067' },
      { id: 'drum-voice-tom',           name: 'Analog Tom',           hint: 'Percussione intonata con inviluppo dinamico',     col: '#E57C72' },
      { id: 'drum-voice-cymbal',        name: 'Crash / Ride Cymbal',  hint: 'Risonatore bronzeo a lunga coda cristallina',     col: '#EB887E' },
      { id: 'drum-voice-woodshaker',    name: 'Woodblock & Shaker',   hint: 'Legnetti risonanti organici + shaker granulare',  col: '#F0948A' }
    ];
    const drumVoices = drumVoiceDefs.map(v => {
      const W = 285, H = 195;
      const p = [
        { key: 'vol',   label: 'Volume', valueText: '1.00',   norm: 0.67 },
        { key: 'pitch', label: 'Pitch',  valueText: '0.0 st', norm: 0.50 },
        { key: 'decay', label: 'Decay',  valueText: '1.0 x',  norm: 0.33 },
        { key: 'drive', label: 'Drive',  valueText: '20 %',   norm: 0.20 }
      ];
      return comp({
        id: v.id, category: 'STRUMENTI', subfolder: 'Voci Singole Percussioni', isDrumSingleVoice: true,
        showVu: true, name: v.name, subtitle: 'Voce Percussione (Faust)', hint: v.hint, colorHex: v.col,
        width: W, height: H,
        moduleFunctionNote: `Voce percussiva singola (${v.name}). Riceve trigger e note MIDI C3.`,
        innerBlocks: [
          { id: 'b0', label: 'Stadio Uscita & Drive', faustCode: 'Gain & Soft Saturation', colour: '#B8433E',
            params: [{ key: 'vol', label: 'Volume', valueText: '1.00', norm: 0.67, isExposed: true }, { key: 'drive', label: 'Drive', valueText: '20 %', norm: 0.20, isExposed: true }] },
          { id: 'b1', label: `Sintesi ${v.name}`, faustCode: 'Resonant Pitch & Env', colour: v.col,
            params: [{ key: 'pitch', label: 'Pitch', valueText: '0.0 st', norm: 0.50, isExposed: true }, { key: 'decay', label: 'Decay', valueText: '1.0 x', norm: 0.33, isExposed: true }] }
        ],
        elements: hubKnobs(p, W, 36, 18, 66, v.col),
        rimJacks: stdInstJacks(W, H, p, 36, 18)
      });
    });

    // 2. Categorie SF2 (14 categorie esatte da PresetCatalog.cpp kCategoryColours)
    const sf2Categories = [
      { id: 'ins-cat-01', folder: 'CATEGORIE SONORE (SF2)', name: 'Piano & Gran Coda (12)',          shortN: 'Piano',       sub: 'Steinway B, Kawai, Osiris, Upright',           col: '#C95A42' },
      { id: 'ins-cat-02', folder: 'CATEGORIE SONORE (SF2)', name: 'Tastiere Elettriche & FM (12)',   shortN: 'E.Keys',      sub: 'Rhodes, Clavicembalo, TX81Z FM, Clavi',        col: '#D9823B' },
      { id: 'ins-cat-03', folder: 'CATEGORIE SONORE (SF2)', name: 'Mallet, Campane & Glass (10)',    shortN: 'Mallets',     sub: 'Marimba, Vibrafono, Hang, Wine Glasses',       col: '#E39B4D' },
      { id: 'ins-cat-04', folder: 'CATEGORIE SONORE (SF2)', name: 'Organi, Fisarmoniche & Harm. (10)', shortN: 'Organ',     sub: 'Organo a Canne, Drawbar, Fisarmonica',         col: '#D66B3D' },
      { id: 'ins-cat-05', folder: 'CATEGORIE SONORE (SF2)', name: 'Chitarre, Arpa & Pizzicati (14)', shortN: 'Guitars',     sub: 'Classica, Elettrica, Arpa, Ukulele',           col: '#CC854A' },
      { id: 'ins-cat-06', folder: 'CATEGORIE SONORE (SF2)', name: 'Bassi Acustici & Synth (12)',     shortN: 'Bass',        sub: 'Contrabbasso, Fingered, TX81Z, Growly',        col: '#8E63A6' },
      { id: 'ins-cat-07', folder: 'CATEGORIE SONORE (SF2)', name: 'Archi Orchestra & Cori (14)',     shortN: 'Strings',     sub: 'Violino, Violoncello, Ensemble, Coro',         col: '#5D89B3' },
      { id: 'ins-cat-08', folder: 'CATEGORIE SONORE (SF2)', name: 'Fiati, Ottoni & Legni (14)',      shortN: 'Brass/Wind',  sub: 'Sax, Tromba, Corno, Flauti Barocchi',          col: '#D68D3C' },
      { id: 'ins-cat-09', folder: 'CATEGORIE SONORE (SF2)', name: 'Strumenti del Mondo & Etnici (14)', shortN: 'World',     sub: 'Erhu, Kalimba, Mbira, Sitar, Balafon',         col: '#6BA37A' },
      { id: 'ins-cat-10', folder: 'CATEGORIE SONORE (SF2)', name: 'Synth Lead & Solisti (16)',       shortN: 'Synth Lead',  sub: 'Square, Saw, Cowsynth, Polysynth',             col: '#D67248' },
      { id: 'ins-cat-11', folder: 'CATEGORIE SONORE (SF2)', name: 'Synth Pad & Atmosfere (16)',      shortN: 'Synth Pad',   sub: 'Sweep, Crystal, Bowed Glass, Space',           col: '#7B76C4' },
      { id: 'ins-cat-12', folder: 'CATEGORIE SONORE (SF2)', name: 'Batterie & Percussioni (14)',     shortN: 'Drums',       sub: 'Kit Studio, TR-808, Brush, Cajon, Timpani',    col: '#B8433E' },
      { id: 'ins-cat-13', folder: 'SPERIMENTALI (SF2)',     name: 'Sperimentali Acustici (10)',     shortN: 'Exp.Acoust.', sub: 'Piano Preparato, Vibrafono ad Arco, Incudine', col: '#C77B58' },
      { id: 'ins-cat-14', folder: 'SPERIMENTALI (SF2)',     name: 'Sperimentali Synth & Glitch (10)',shortN: 'Exp.Synth',   sub: 'Cyborg Noise, Glitch, Squidotron, SFX',        col: '#BF5294' }
    ].map(c => {
      const isPianoCat = (c.id === 'ins-cat-01');
      const W = isPianoCat ? 403 : 352, H = 226;
      const p = [
        { key: 'vol',     label: 'Volume',    valueText: '1.00',    norm: 0.67 },
        { key: 'program', label: 'Strumento', valueText: '1 SND',   norm: 0.08,
          note: isPianoCat ? 'Controlla Strumento (solo all\'interno della categoria piano)' : undefined },
        { key: 'cutoff',  label: 'Cutoff',    valueText: '4800 Hz', norm: 0.64,
          note: isPianoCat ? 'Chiudendo la manopola tagli le frequenze alte; aprendola rendi il timbro brillante e presente.' : undefined },
        { key: 'decay',   label: 'Decay',     valueText: '1.20 s',  norm: 0.30 }
      ];
      if (isPianoCat) {
        p.push({
          key: 'pitch_bend',
          label: 'Pitch',
          valueText: '0.0 st',
          norm: 0.50,
          note: 'Piega temporaneamente l\'intonazione delle note verso l\'alto o verso il basso (MIDI 14-bit), tornando automaticamente al centro al rilascio.'
        });
      }
      return comp({
        id: c.id, category: 'STRUMENTI', subfolder: c.folder, showVu: true,
        name: c.name, sidebarTitle: c.name, subtitle: `${c.shortN} • SF2 SoundFont`, hint: c.sub, colorHex: c.col,
        width: W, height: H,
        moduleFunctionNote: `Modulo SoundBank categoria ${c.name}: ${c.sub}.`,
        elements: [
          el('hub_combo', 14, 58, W - 28, 21, `SF2: ${c.shortN} — Preset #01`, 'Selettore suoni interno categoria + caricamento .sf2', { fillColor: '#F3ECDC' }),
          ...hubKnobs(p, W, 42, 18, 88, c.col)
        ],
        rimJacks: stdInstJacks(W, H, p, 42, 18)
      });
    });

    const bankAllParams = [
      { key: 'vol',     label: 'Volume',    valueText: '1.00',    norm: 0.67 },
      { key: 'bank',    label: 'Categoria', valueText: '1 CAT',   norm: 0.07 },
      { key: 'program', label: 'Strumento', valueText: '1 SND',   norm: 0.01 },
      { key: 'cutoff',  label: 'Cutoff',    valueText: '4800 Hz', norm: 0.64 },
      { key: 'decay',   label: 'Decay',     valueText: '1.20 s',  norm: 0.30 }
    ];

    const feltParams = [
      { key: 'vol',    label: 'Volume', valueText: '1.00',    norm: 0.67 },
      { key: 'cutoff', label: 'Cutoff', valueText: '3600 Hz', norm: 0.56 },
      { key: 'decay',  label: 'Decay',  valueText: '1.35 s',  norm: 0.32 }
    ];

    const vaParams = [
      { key: 'vol',    label: 'Volume',    valueText: '1.00',    norm: 0.67 },
      { key: 'decay',  label: 'Decay',     valueText: '0.65 s',  norm: 0.25 },
      { key: 'cutoff', label: 'Cutoff',    valueText: '3200 Hz', norm: 0.52 },
      { key: 'res',    label: 'Risonanza', valueText: '1.4',     norm: 0.20 }
    ];

    const thereminParams = [
      { key: 'vol',   label: 'Volume', valueText: '1.00',    norm: 0.67 },
      { key: 'scale', label: 'Scala',  valueText: 'Minore',  norm: 0.20 },
      { key: 'decay', label: 'Glide',  valueText: '0.045 s', norm: 0.18 }
    ];

    const karplusParams = [
      { key: 'vol',    label: 'Volume',     valueText: '1.00',    norm: 0.67 },
      { key: 'decay',  label: 'Damping',    valueText: '1.50 s',  norm: 0.36 },
      { key: 'cutoff', label: 'Brilliance', valueText: '4500 Hz', norm: 0.60 }
    ];

    const drumKitParams = [
      { key: 'vol',   label: 'Volume', valueText: '1.00',   norm: 0.67 },
      { key: 'pitch', label: 'Pitch',  valueText: '0.0 st', norm: 0.50 },
      { key: 'decay', label: 'Decay',  valueText: '1.0 x',  norm: 0.33 }
    ];

    const daisyDrumParams = [
      { key: 'vol',   label: 'Volume', valueText: '1.00',   norm: 0.67 },
      { key: 'pitch', label: 'Pitch',  valueText: '0.0 st', norm: 0.50 },
      { key: 'decay', label: 'Decay',  valueText: '1.0 s',  norm: 0.31 },
      { key: 'punch', label: 'Punch',  valueText: '45 %',   norm: 0.45 }
    ];

    const vstInstParams = [
      { key: 'vol',    label: 'Volume',  valueText: '1.00', norm: 0.67 },
      { key: 'macro1', label: 'Macro 1', valueText: '0.50', norm: 0.50 },
      { key: 'macro2', label: 'Macro 2', valueText: '0.50', norm: 0.50 },
      { key: 'macro3', label: 'Macro 3', valueText: '0.50', norm: 0.50 },
      { key: 'macro4', label: 'Macro 4', valueText: '0.50', norm: 0.50 }
    ];

    // 3. Moduli Hardware & Vision AI
    const modRockPi = comp({
      id: 'rockpi', category: 'MODULI', subfolder: 'Core & Uscite', nodeType: 'RockPiCentral',
      showVu: true, hideTabBtn: true,
      name: 'MiMO Core', subtitle: 'Rock Pi 4 Plus - Hub I2C + Audio', hint: 'Scheda centrale con 5 ingressi hardware I2C/Audio',
      colorHex: '#425468', width: 350, height: 218,
      moduleFunctionNote: 'Hub centrale MiMO Rock Pi 4+: somma le porte hardware P1..P5 verso Song Mixer / Master.',
      elements: [
        el('hub_rockpi_diagram', 12, 42, 326, 162, 'MiMO Core', 'Scheda Rock Pi 4B+ + Stato Porte P1..P5')
      ],
      rimJacks: [
        ...[0.1490, 0.2958, 0.4426, 0.5895, 0.7349].map((f, idx) =>
          jack('in', 'audio', `audio:p${idx + 1} (Porta P${idx + 1})`, Math.round(350 * f), `Ingresso audio hardware Porta P${idx + 1}`, null, {
            side: 'bottom', x: Math.round(350 * f), y: 218, edgeTag: `P${idx + 1}`, colorHex: '#FCFAF2'
          })
        ),
        jack('out', 'audio', 'audio:out (Sum OUT)', Math.round(218 * 0.52), 'Somma audio hardware verso Mixer o Master', null, {
          side: 'right', x: 350, y: Math.round(218 * 0.52), colorHex: '#FCFAF2'
        })
      ]
    });

    const modMaster = comp({
      id: 'master', category: 'MODULI', subfolder: 'Core & Uscite', nodeType: 'MasterOut',
      showVu: true, hideTabBtn: true,
      name: 'Master Audio Out', subtitle: 'Uscita Stereo Principale', hint: 'Uscita finale verso cuffie / scheda audio',
      colorHex: '#4F647B', width: 165, height: 155,
      moduleFunctionNote: 'Uscita stereo master finale con controllo Volume e meter reale.',
      elements: [
        el('knob_lg', 25, 52, 115, 88, 'Master Vol', 'Volume uscita master', { valueText: '1.00', norm: 0.67, accentColor: '#8FB996' })
      ],
      rimJacks: [
        jack('in', 'audio', 'audio:in (Stereo IN)', 32, 'Ingresso stereo master finale', null, { side: 'left', y: 32, colorHex: '#FCFAF2' }),
        jack('in', 'cv', 'param:direct.vol (Master Vol)', 83, 'Modulazione CV Master Vol', null, { side: 'bottom', x: 83, y: 155, colorHex: '#A09B91' })
      ]
    });

    const subMasterParams = [
      { key: 'vol', label: 'Volume', valueText: '1.00', norm: 0.67 },
      { key: 'pan', label: 'Pan',    valueText: 'C',    norm: 0.50 }
    ];
    const modSubmaster = comp({
      id: 'node-submaster', category: 'MODULI', subfolder: 'Core & Uscite', nodeType: 'HardwareModule',
      showVu: true, hideTabBtn: true,
      name: 'Sub-Master Canzone', subtitle: 'Mixer Stereo di Sezione', hint: 'Bus stereo intermedio per raggruppare tracce e strumenti',
      colorHex: '#8FB996', width: 230, height: 180,
      moduleFunctionNote: 'Bus stereo Sub-Master con Volume, Pan e modulazioni CV.',
      elements: hubKnobs(subMasterParams, 230, 18, 18, 62, '#8FB996', { knobH: 88 }),
      rimJacks: [
        jack('in',  'audio', 'audio:in (Bus IN)',   90, 'Ingresso audio bus stereo', null, { side: 'left', y: 90, colorHex: '#FCFAF2' }),
        jack('out', 'audio', 'audio:out (Bus OUT)', 90, 'Uscita stereo verso Mixer/Master', null, { side: 'right', x: 230, y: 90, colorHex: '#FCFAF2' }),
        ...knobParamPins(subMasterParams, 230, 180, 18, 18, 'direct')
      ]
    });

    const modEye = buildVisionModule({
      id: 'hw-eye', subfolder: 'Vision AI — Mani', name: 'Modulo Mani', sidebarTitle: 'Modulo Mani AI',
      subtitle: 'Tracking Mani 3D DX / SX', colorHex: '#5D7690',
      camLabel: 'MediaPipe Hands 60 FPS', infoLabel: 'Mani: 2 rilevate • 60 FPS', overlayKind: 'hand',
      note: 'Tracking 3D Mani Destra e Sinistra in tempo reale con uscita Palmo, Dita e Pinch Trigger.',
      groups: [
        {
          id: 'eye_dx', name: 'Mano Destra (DX)', expanded: true, instPinId: 'inst:dx',
          subgroups: [
            { id: 'eye_dx_palm', name: 'Palmo 3D', expanded: true, items: [
              { pinId: 'mod:dx_x',    label: 'Posizione Orizz. X', colorHex: '#68BBF8', hint: 'CV X' },
              { pinId: 'mod:dx_y',    label: 'Altezza Vert. Y',    colorHex: '#F5CB58', hint: 'CV Y' },
              { pinId: 'mod:dx_z',    label: 'Distanza / Prof. Z', colorHex: '#FF7575', hint: 'CV Z' },
              { pinId: 'mod:dx_fist', label: 'Apertura / Pugno',   colorHex: '#7DE493', hint: 'CV Fist' },
              { pinId: 'mod:dx_tilt', label: 'Inclinazione Polso', colorHex: '#FF9F64', hint: 'CV Tilt' }
            ]},
            { id: 'eye_dx_fingers', name: 'Dita & Falangi', expanded: false, items: [
              { pinId: 'mod:dx_thumb', label: 'Chiusura Pollice',  colorHex: '#60D892' },
              { pinId: 'mod:dx_idx',   label: 'Chiusura Indice',   colorHex: '#CCA8F9' },
              { pinId: 'mod:dx_mid',   label: 'Chiusura Medio',    colorHex: '#68BBF8' },
              { pinId: 'mod:dx_rng',   label: 'Chiusura Anulare',  colorHex: '#FF9F64' },
              { pinId: 'mod:dx_pky',   label: 'Chiusura Mignolo',  colorHex: '#FF7575' }
            ]},
            { id: 'eye_dx_pinches', name: 'Trigger Pinch', expanded: false, items: [
              { pinId: 'trigger:dx_pinch_idx', label: 'Pinch Indice',  colorHex: '#FF7A18', trig: true },
              { pinId: 'trigger:dx_pinch_mid', label: 'Pinch Medio',   colorHex: '#FF7A18', trig: true },
              { pinId: 'trigger:dx_pinch_rng', label: 'Pinch Anulare', colorHex: '#FF7A18', trig: true },
              { pinId: 'trigger:dx_pinch_pky', label: 'Pinch Mignolo', colorHex: '#FF7A18', trig: true }
            ]}
          ]
        },
        {
          id: 'eye_sx', name: 'Mano Sinistra (SX)', expanded: false, instPinId: 'inst:sx',
          subgroups: [
            { id: 'eye_sx_palm', name: 'Palmo 3D', expanded: true, items: [
              { pinId: 'mod:sx_x', label: 'Posizione X', colorHex: '#68BBF8' },
              { pinId: 'mod:sx_y', label: 'Altezza Y', colorHex: '#F5CB58' },
              { pinId: 'mod:sx_z', label: 'Prof. Z', colorHex: '#FF7575' },
              { pinId: 'mod:sx_fist', label: 'Apertura / Pugno', colorHex: '#7DE493' },
              { pinId: 'mod:sx_tilt', label: 'Polso', colorHex: '#FF9F64' }
            ]}
          ]
        }
      ]
    });

    const modBrows = buildVisionModule({
      id: 'hw-brows', subfolder: 'Vision AI — Volto', name: 'Modulo Sopracciglia', sidebarTitle: 'Sopracciglia AI',
      subtitle: 'Alzata & Aggrott. DX / SX', colorHex: '#CCA8F9',
      camLabel: 'Face Mesh — Brows AI', infoLabel: 'Volto rilevato • 60 FPS', overlayKind: 'face_brows',
      note: 'Estrae alzata, aggrottamento e trigger di espressione da Sopracciglia DX e SX.',
      groups: [
        { id: 'brows_dx', name: 'Sopracciglia DX', expanded: true, instPinId: 'inst:dx', items: [
          { pinId: 'mod:brow_dx_lift',      label: 'Alzata DX',        colorHex: '#68BBF8' },
          { pinId: 'mod:brow_dx_furrow',    label: 'Aggrottamento DX', colorHex: '#CCA8F9' },
          { pinId: 'trigger:brow_dx_raise', label: 'Trigger Alza DX',  colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:brow_dx_furrow',label: 'Trig. Aggrotta DX',colorHex: '#FF7A18', trig: true }
        ]},
        { id: 'brows_sx', name: 'Sopracciglia SX', expanded: true, instPinId: 'inst:sx', items: [
          { pinId: 'mod:brow_sx_lift',      label: 'Alzata SX',        colorHex: '#F5CB58' },
          { pinId: 'mod:brow_sx_furrow',    label: 'Aggrottamento SX', colorHex: '#FF9F64' },
          { pinId: 'trigger:brow_sx_raise', label: 'Trigger Alza SX',  colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:brow_sx_furrow',label: 'Trig. Aggrotta SX',colorHex: '#FF7A18', trig: true }
        ]},
        { id: 'brows_sync', name: 'Asse & Sincronia', expanded: false, items: [
          { pinId: 'mod:brows_tilt',   label: 'Tilt DX / SX',     colorHex: '#7DE493' },
          { pinId: 'trigger:brows_both',label: 'Trigger Entrambe', colorHex: '#FF7A18', trig: true }
        ]}
      ]
    });

    const modEyes = buildVisionModule({
      id: 'hw-eyes', subfolder: 'Vision AI — Volto', name: 'Modulo Occhi', sidebarTitle: 'Occhi AI',
      subtitle: 'Blink, Aperture & Sguardo', colorHex: '#68BBF8',
      camLabel: 'Face Mesh — Eye Tracking', infoLabel: 'Sguardo & Blink AI', overlayKind: 'face_eyes',
      note: 'Aperture palpebre DX/SX, trigger occhiolino, sguardo X/Y e occhi spalancati.',
      groups: [
        { id: 'eyes_dx', name: 'Occhio Destro (DX)', expanded: true, instPinId: 'inst:dx', items: [
          { pinId: 'mod:eye_dx_open',    label: 'Apertura DX',       colorHex: '#68BBF8' },
          { pinId: 'mod:eye_dx_blink',   label: 'Chiusura / Blink',  colorHex: '#CCA8F9' },
          { pinId: 'trigger:eye_dx_blink',label: 'Trigger Blink DX', colorHex: '#FF7A18', trig: true }
        ]},
        { id: 'eyes_sx', name: 'Occhio Sinistro (SX)', expanded: true, instPinId: 'inst:sx', items: [
          { pinId: 'mod:eye_sx_open',    label: 'Apertura SX',       colorHex: '#F5CB58' },
          { pinId: 'mod:eye_sx_blink',   label: 'Chiusura / Blink',  colorHex: '#FF9F64' },
          { pinId: 'trigger:eye_sx_blink',label: 'Trigger Blink SX', colorHex: '#FF7A18', trig: true }
        ]},
        { id: 'eyes_gaze', name: 'Sguardo & Stupore', expanded: false, items: [
          { pinId: 'mod:gaze_x', label: 'Sguardo Orizz. X', colorHex: '#60D892' },
          { pinId: 'mod:gaze_y', label: 'Sguardo Vert. Y',  colorHex: '#7DE493' },
          { pinId: 'mod:eyes_wide', label: 'Occhi Spalancati', colorHex: '#FF7575' },
          { pinId: 'trigger:eyes_double_blink', label: 'Trig. Doppio Blink', colorHex: '#FF7A18', trig: true }
        ]}
      ]
    });

    const modSmile = buildVisionModule({
      id: 'hw-smile', subfolder: 'Vision AI — Volto', name: 'Modulo Sorriso', sidebarTitle: 'Sorriso AI',
      subtitle: 'Sorriso, Larghezza & Bocca', colorHex: '#FF9F64',
      camLabel: 'Face Mesh — Smile & Mouth', infoLabel: 'Analisi Labbra & Jaw', overlayKind: 'face_smile',
      note: 'Sorriso espressivo, larghezza labbra, apertura bocca e trigger pop/smile.',
      groups: [
        { id: 'smile_main', name: 'Sorriso & Bocca', expanded: true, items: [
          { pinId: 'mod:smile_amount',  label: 'Intensita\' Sorriso', colorHex: '#FF9F64' },
          { pinId: 'mod:smile_width',   label: 'Larghezza Sorriso',   colorHex: '#F5CB58' },
          { pinId: 'mod:mouth_open',    label: 'Apertura Bocca',      colorHex: '#68BBF8' },
          { pinId: 'trigger:smile_snap',label: 'Trigger Sorriso',     colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:mouth_pop', label: 'Trigger Pop Bocca',   colorHex: '#FF7A18', trig: true }
        ]},
        { id: 'smile_sides', name: 'Sorriso DX / SX', expanded: false, items: [
          { pinId: 'mod:smile_dx', label: 'Sorriso DX', colorHex: '#60D892' },
          { pinId: 'mod:smile_sx', label: 'Sorriso SX', colorHex: '#CCA8F9' }
        ]}
      ]
    });

    const modMustache = buildVisionModule({
      id: 'hw-mustache', subfolder: 'Vision AI — Volto', name: 'Modulo Baffi', sidebarTitle: 'Baffi AI',
      subtitle: 'Arriccio & Micro-Guizzi', colorHex: '#F5CB58',
      camLabel: 'Face Mesh — Upper Lip AI', infoLabel: 'Micro-guizzi labbro', overlayKind: 'face_mustache',
      note: 'Arriccio baffi DX/SX, micro-oscillazione espressiva e trigger guizzi.',
      groups: [
        { id: 'baffi_curl', name: 'Arriccio & Guizzo Baffi', expanded: true, items: [
          { pinId: 'mod:baffi_curl',    label: 'Arriccio Baffi',       colorHex: '#F5CB58' },
          { pinId: 'mod:baffi_wiggle',  label: 'Micro-Guizzo Baffi',   colorHex: '#FF9F64' },
          { pinId: 'trigger:baffi_twitch', label: 'Trigger Guizzo Baffi', colorHex: '#FF7A18', trig: true }
        ]},
        { id: 'baffi_sides', name: 'Baffi DX / SX', expanded: true, items: [
          { pinId: 'mod:baffi_dx',       label: 'Arriccio DX',      colorHex: '#68BBF8' },
          { pinId: 'mod:baffi_sx',       label: 'Arriccio SX',      colorHex: '#7DE493' },
          { pinId: 'trigger:baffi_dx_snap', label: 'Trigger Guizzo DX', colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:baffi_sx_snap', label: 'Trigger Guizzo SX', colorHex: '#FF7A18', trig: true }
        ]}
      ]
    });

    const modBody = buildVisionModule({
      id: 'hw-body', subfolder: 'Vision AI — Corpo', name: 'Modulo Corpo Intero', sidebarTitle: 'Corpo Intero AI',
      subtitle: 'Arti DX/SX, Busto & Gambe', colorHex: '#60D892',
      camLabel: 'MediaPipe Pose 33 Landmark', infoLabel: 'Scheletro Completo 3D', overlayKind: 'body',
      note: 'Tracking completo corpo umano: baricentro, testa, braccia e gambe DX/SX.',
      groups: [
        { id: 'body_core', name: 'Baricentro, Testa & Busto', expanded: true, items: [
          { pinId: 'mod:body_x',     label: 'Posizione Corpo X',   colorHex: '#68BBF8' },
          { pinId: 'mod:body_y',     label: 'Altezza / Salto Y',   colorHex: '#F5CB58' },
          { pinId: 'mod:body_z',     label: 'Distanza / Scala Z',  colorHex: '#FF7575' },
          { pinId: 'mod:head_x',     label: 'Testa Orizz. X',      colorHex: '#CCA8F9' },
          { pinId: 'mod:head_y',     label: 'Testa Vert. Y',       colorHex: '#FF9F64' },
          { pinId: 'mod:torso_lean', label: 'Inclinazione Busto',  colorHex: '#7DE493' }
        ]},
        { id: 'body_arm_dx', name: 'Braccio Destro (DX)', expanded: true, instPinId: 'inst:dx', items: [
          { pinId: 'mod:arm_dx_x',     label: 'Polso DX Orizz. X',     colorHex: '#68BBF8' },
          { pinId: 'mod:arm_dx_y',     label: 'Polso DX Altezza Y',   colorHex: '#F5CB58' },
          { pinId: 'mod:elbow_dx_x',   label: 'Gomito DX X',          colorHex: '#60D892' },
          { pinId: 'mod:elbow_dx_y',   label: 'Gomito DX Y',          colorHex: '#CCA8F9' },
          { pinId: 'mod:arm_dx_bend',  label: 'Piegamento Gomito DX', colorHex: '#FF9F64' },
          { pinId: 'mod:arm_dx_raise', label: 'Alzata Braccio DX',    colorHex: '#7DE493' }
        ]},
        { id: 'body_arm_sx', name: 'Braccio Sinistro (SX)', expanded: false, instPinId: 'inst:sx', items: [] },
        { id: 'body_leg_dx', name: 'Gamba Destra (DX)',    expanded: false, items: [] },
        { id: 'body_leg_sx', name: 'Gamba Sinistra (SX)',  expanded: false, items: [] }
      ]
    });

    const modGestHands = buildVisionModule({
      id: 'hw-gest-hands', subfolder: 'Vision AI — Gesture', name: 'Gesture Mani', sidebarTitle: 'Gesture Mani',
      subtitle: 'Categorie Pose DX/SX ON/OFF', colorHex: '#68BBF8',
      camLabel: 'Classifier Pose Mani', infoLabel: 'Pugno, Pace, Thumb, Snap', overlayKind: 'gest_hands',
      note: 'Riconoscimento pose statiche e colpi d\'aria su Mano DX e Mano SX.',
      groups: [
        { id: 'gh_dx', name: 'Pose Mano Destra (DX)', expanded: true, instPinId: 'inst:dx', items: [
          { pinId: 'trigger:g_dx_fist',       label: 'Pugno Chiuso DX',   colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_open',       label: 'Mano Aperta DX',    colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_thumb_up',   label: 'Pollice Su DX',     colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_thumb_down', label: 'Pollice Giu\' DX',  colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_victory',    label: 'Vittoria / Pace DX',colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_point',      label: 'Indice Puntato DX', colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_gun',        label: 'Pistola / L DX',    colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_shaka',      label: 'Shaka / Surf DX',   colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_rock',       label: 'Rock / Corna DX',   colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_ok',         label: 'OK / Anello DX',    colorHex: '#FF7A18', trig: true },
          { pinId: 'mod:g_dx_conf',           label: 'Presenza Mano DX',  colorHex: '#68BBF8' }
        ]},
        { id: 'gh_sx', name: 'Pose Mano Sinistra (SX)', expanded: false, instPinId: 'inst:sx', items: [] },
        { id: 'gh_dyn', name: 'Colpi Aria, Swipe & Battimani', expanded: true, items: [
          { pinId: 'trigger:g_dx_snap',    label: 'Colpo Giu\' Aria DX', colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_sx_snap',    label: 'Colpo Giu\' Aria SX', colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_swipe',   label: 'Swipe Rapido DX',     colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_sx_swipe',   label: 'Swipe Rapido SX',     colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_dx_wave',    label: 'Saluto / Onda DX',    colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_sx_wave',    label: 'Saluto / Onda SX',    colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:g_clap',       label: 'Battimani DX+SX',     colorHex: '#FF7A18', trig: true },
          { pinId: 'mod:g_hands_speed',    label: 'Velocita\' Mani',     colorHex: '#F5CB58' }
        ]}
      ]
    });

    const modGestFace = buildVisionModule({
      id: 'hw-gest-face', subfolder: 'Vision AI — Gesture', name: 'Gesture Volto & Testa', sidebarTitle: 'Gesture Volto',
      subtitle: 'Occhi, Bocca, Cenni ON/OFF', colorHex: '#CCA8F9',
      camLabel: 'Face Gesture Detector', infoLabel: 'Wink, Nod, Shake, Kiss', overlayKind: 'gest_face',
      note: 'Trigger rapidi da espressioni facciali e cenni della testa.',
      groups: [
        { id: 'gf_eyes', name: 'Occhi & Sopracciglia', expanded: true, items: [
          { pinId: 'trigger:gf_wink_dx',    label: 'Occhiolino DX',   colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:gf_wink_sx',    label: 'Occhiolino SX',   colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:gf_brows_up',   label: 'Alzata Rapida',   colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:gf_brows_frown',label: 'Sguardo Serio',   colorHex: '#FF7A18', trig: true }
        ]},
        { id: 'gf_mouth', name: 'Bocca & Espressioni', expanded: true, items: [
          { pinId: 'trigger:gf_smile',   label: 'Sorriso Deciso', colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:gf_mouth_o', label: 'Bocca O / Pop',  colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:gf_kiss',    label: 'Bacio / Pucker', colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:gf_smirk',   label: 'Smorfia Baffi',  colorHex: '#FF7A18', trig: true }
        ]},
        { id: 'gf_head', name: 'Testa & Cenni', expanded: false, items: [] }
      ]
    });

    const modGestBody = buildVisionModule({
      id: 'hw-gest-body', subfolder: 'Vision AI — Gesture', name: 'Gesture Corpo', sidebarTitle: 'Gesture Corpo',
      subtitle: 'Pose, Salto, Passi ON/OFF', colorHex: '#7DE493',
      camLabel: 'Body Pose Classifier', infoLabel: 'T-Pose, Salto, Energia', overlayKind: 'gest_body',
      note: 'Trigger di postura corpo intero (T-Pose, Braccia Su, Salto, Squat, Energia).',
      groups: [
        { id: 'gb_arms', name: 'Braccia & Pose', expanded: true, items: [
          { pinId: 'trigger:gb_arm_dx_up',    label: 'Braccio DX Alzato',  colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:gb_arm_sx_up',    label: 'Braccio SX Alzato',  colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:gb_arms_both_up', label: 'Entrambe Braccia Su',colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:gb_tpose',        label: 'T-Pose Braccia Aperte', colorHex: '#FF7A18', trig: true }
        ]},
        { id: 'gb_torso', name: 'Busto, Salto & Energia', expanded: true, items: [
          { pinId: 'mod:gb_lean_x',  label: 'Piega Busto DX / SX', colorHex: '#68BBF8' },
          { pinId: 'mod:gb_energy',  label: 'Energia Movimento',   colorHex: '#FF9F64' },
          { pinId: 'trigger:gb_jump',label: 'Salto / Stacco',      colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:gb_squat',label:'Squat / Abbassam.',   colorHex: '#FF7A18', trig: true }
        ]},
        { id: 'gb_legs', name: 'Passi & Gambe DX / SX', expanded: false, items: [] }
      ]
    });

    const modGestSocial = buildVisionModule({
      id: 'hw-gest-social', subfolder: 'Vision AI — Gesture', name: 'Gesture Social', sidebarTitle: 'Gesture Social',
      subtitle: 'Tocco Multi-Persona ON/OFF', colorHex: '#FF9F64',
      camLabel: 'Multi-Person Interaction', infoLabel: '2+ Persone • Social AI', overlayKind: 'gest_social',
      note: 'Rileva interazioni sociali multi-persona (batti cinque, pugno, stretta di mano, abbraccio).',
      groups: [
        { id: 'sc_hands', name: 'Contatti Mani (2+ Persone)', expanded: true, items: [
          { pinId: 'trigger:sc_high_five',   label: 'Batti il Cinque',       colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:sc_fist_bump',   label: 'Pugno contro Pugno',    colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:sc_hands_touch', label: 'Tocco Mani',            colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:sc_handshake',   label: 'Mani Unite (Hold)',     colorHex: '#FF7A18', trig: true },
          { pinId: 'mod:sc_hands_dist',      label: 'Prossimita\' Mani',     colorHex: '#68BBF8' }
        ]},
        { id: 'sc_bodies', name: 'Contatti Corpo & Vicinanza', expanded: true, items: [
          { pinId: 'trigger:sc_shoulder_tap', label: 'Tocco Spalla',         colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:sc_head_pat',     label: 'Tocco Testa',          colorHex: '#FF7A18', trig: true },
          { pinId: 'trigger:sc_hug_close',    label: 'Abbraccio / Vicini',   colorHex: '#FF7A18', trig: true },
          { pinId: 'mod:sc_people_dist',      label: 'Vicinanza Corpi',      colorHex: '#7DE493' },
          { pinId: 'mod:sc_people_count',     label: 'Numero Persone',       colorHex: '#F5CB58' }
        ]}
      ]
    });

    const modDrum = comp({
      id: 'hw-drum', category: 'MODULI', subfolder: 'Hardware Fisico', nodeType: 'HardwareModule',
      portBadge: 'P1', showVu: false, hideTabBtn: true,
      name: 'Modulo Percussioni Piezo', sidebarTitle: 'Batteria Piezo',
      subtitle: '1-5 Sensori Tattili Indipendenti', hint: 'Trigger 4 pad + rimshot (espandibile a 5)',
      colorHex: '#4F647B', width: 265, height: 196,
      moduleFunctionNote: 'Hardware Modulo Batteria con 4 pad tattili piezo collassati (196px) espandibili a 5 con pin Velocity + Audio RAW.',
      elements: [
        el('accordion', 12, 46, 241, 20, 'PAD ATTIVI: 1 2 3 4 +', 'Selettore numero sensori piezo collegati'),
        el('hub_out_row', 12, 72,  241, 26, '▶ Pad 1 (Kick)',   'Pad piezo 1', { accentColor: '#FF7A18', hasTest: true, showOnOff: true }),
        el('hub_out_row', 12, 100, 241, 26, '▶ Pad 2 (Snare)',  'Pad piezo 2', { accentColor: '#FF7A18', hasTest: true, showOnOff: true }),
        el('hub_out_row', 12, 128, 241, 26, '▶ Pad 3 (Hi-Hat)', 'Pad piezo 3', { accentColor: '#FF7A18', hasTest: true, showOnOff: true }),
        el('hub_out_row', 12, 156, 241, 26, '▶ Pad 4 (Tom)',    'Pad piezo 4', { accentColor: '#FF7A18', hasTest: true, showOnOff: true })
      ],
      rimJacks: [
        jack('out', 'audio', 'audio:out (Top Plug)', 29, 'Uscita audio verso MiMO Core P1', null, { side: 'top', x: 29, y: 0, colorHex: '#FCFAF2' }),
        jack('out', 'inst',  'inst:out (Strumenti)', 17, 'Collega l\'intera batteria a Drum Kit / Synth', null, { side: 'right', x: 265, y: 17, colorHex: '#FF7575' }),
        jack('out', 'trig',  'trigger:piezo1 (Pad 1)', 85,  'Trigger Pad 1', null, { side: 'right', x: 265, y: 85,  edgeTag: 'P1', colorHex: '#FF7A18' }),
        jack('out', 'trig',  'trigger:piezo2 (Pad 2)', 113, 'Trigger Pad 2', null, { side: 'right', x: 265, y: 113, edgeTag: 'P2', colorHex: '#FF7A18' }),
        jack('out', 'trig',  'trigger:piezo3 (Pad 3)', 141, 'Trigger Pad 3', null, { side: 'right', x: 265, y: 141, edgeTag: 'P3', colorHex: '#FF7A18' }),
        jack('out', 'trig',  'trigger:piezo4 (Pad 4)', 169, 'Trigger Pad 4', null, { side: 'right', x: 265, y: 169, edgeTag: 'P4', colorHex: '#FF7A18' })
      ]
    });

    const modMic = comp({
      id: 'hw-mic', category: 'MODULI', subfolder: 'Hardware Fisico', nodeType: 'HardwareModule',
      portBadge: 'MIC', showVu: true, hideTabBtn: true,
      name: 'Microfono Live & Pitch', sidebarTitle: 'Microfono Live',
      subtitle: 'Trigger, Pitch CV & Envelope', hint: 'Audio IN, rilevatore transienti, Pitch Tracker ed Envelope',
      colorHex: '#6B85A1', width: 260, height: 260,
      moduleFunctionNote: 'Analizza ingresso microfono in tempo reale estraendo Trigger transienti, Pitch CV vocale, Dynamic Envelope e Gate VOX.',
      elements: [
        el('hub_vu_mic', 12, 46, 236, 22, 'VU Soglia', 'Livello RMS & Threshold'),
        el('btn_action', 12, 72, 108, 20, 'MODO: Percussioni', 'Switch Percussivo / Melodico', { fillColor: '#E9B949' }),
        el('lcd', 126, 72, 122, 20, 'VOX: RILEVATA', 'Indicatore attivita\' vocale'),
        el('hub_out_row', 12, 96,  236, 24, 'Trigger Colpo', 'Impulso su picco',     { accentColor: '#FF7A18', hasTest: true }),
        el('hub_out_row', 12, 124, 236, 24, 'Pitch CV (Voce)','Nota rilevata 0-1',    { accentColor: '#68BBF8', hintText: 'pitch' }),
        el('hub_out_row', 12, 152, 236, 24, 'Dynamic Env',   'Follower volume',      { accentColor: '#FF9F64', hintText: 'env' }),
        el('hub_out_row', 12, 180, 236, 24, 'Gate Voce',     'Gate binario VOX',     { accentColor: '#60D892', hintText: 'gate' }),
        el('hub_combo',   12, 214, 236, 22, 'Mic: Default Audio Input', 'Selettore periferica microfono')
      ],
      rimJacks: [
        jack('out', 'audio', 'audio:out (Top Plug)', 29, 'Audio diretto verso MiMO Core', null, { side: 'top', x: 29, y: 0, colorHex: '#FCFAF2' }),
        jack('out', 'inst',  'inst:out (Strumenti)', 17, 'Invia voce/pitch a Synth o Autotune', null, { side: 'right', x: 260, y: 17, colorHex: '#FF7575' }),
        jack('out', 'trig',  'trigger:out (TRIG)',   108, 'Trigger colpo microfonico', null, { side: 'right', x: 260, y: 108, colorHex: '#FF7A18' }),
        jack('out', 'cv',    'mod:pitch (Pitch CV)', 136, 'Frequenza voce tracciata', null, { side: 'right', x: 260, y: 136, colorHex: '#68BBF8' }),
        jack('out', 'cv',    'mod:env (Dynamic Env)',164, 'Envelope follower audio',   null, { side: 'right', x: 260, y: 164, colorHex: '#FF9F64' }),
        jack('out', 'cv',    'mod:gate (Gate Voce)', 192, 'Gate vocale On/Off',        null, { side: 'right', x: 260, y: 192, colorHex: '#60D892' })
      ]
    });

    const modMidiKbd = comp({
      id: 'hw-midi-keyboard', category: 'MODULI', subfolder: 'MIDI & CV', nodeType: 'HardwareModule',
      portBadge: 'KBD', showVu: false, hideTabBtn: true,
      name: 'Tastiera MIDI USB', sidebarTitle: 'Tastiera MIDI USB',
      subtitle: 'Interfaccia USB / DIN Live', hint: 'Mini-Tastiera 1 Ottava, MIDI out & Pitch/Gate/Vel CV',
      colorHex: '#5F587A', width: 324, height: 188,
      moduleFunctionNote: 'Riceve eventi NoteOn/Off dalla tastiera USB/DIN reale e dai tasti interattivi, generando tutti i segnali MIDI + CV/Gate/Velocity.',
      elements: [
        el('hub_status_pill', 12, 38, 266, 18, 'Stato: Disconnessa', 'Stato connessione USB MIDI', { fillColor: 'rgba(255,255,255,0.12)', strokeColor: 'rgba(255,255,255,0.35)', textColor: '#EDF1F7', accentColor: '#8E99A8' }),
        el('hub_combo', 12, 59, 266, 20, 'Seleziona dispositivo MIDI...', 'Sorgente periferica MIDI', { fillColor: 'rgba(24,26,34,0.85)', strokeColor: '#FCFAF2', textColor: '#9AA6B8' }),
        el('lcd', 12, 82, 266, 20, 'NOTA: C3 (48) | VEL: 85% | CV: 0.25', 'Monitor nota attiva', { fillColor: '#111319', strokeColor: '#FCFAF2', textColor: '#FCFAF2' }),
        el('hub_midi_keys', 12, 105, 266, 73, 'Tastiera 1 Ottava Interattiva', 'Suonabile con click del mouse o tastiera QWERTY')
      ],
      rimJacks: [
        jack('out', 'audio', 'audio:out (AUD)',   38,  'Anteprima audio interna tastiera', null, { side: 'right', x: 324, y: 38,  edgeTag: 'AUD',  colorHex: '#FCFAF2' }),
        jack('out', 'midi',  'midi:out (MIDI)',   64,  'Flusso polifonico MIDI Out',       null, { side: 'right', x: 324, y: 64,  edgeTag: 'MIDI', colorHex: '#CCA8F9' }),
        jack('out', 'trig',  'trigger:out (TRG)', 90,  'Trigger su pressione tasto',       null, { side: 'right', x: 324, y: 90,  edgeTag: 'TRG',  colorHex: '#FF7A18' }),
        jack('out', 'cv',    'cv:pitch (CV)',     116, 'Volts/Oct Pitch CV 0..1',          null, { side: 'right', x: 324, y: 116, edgeTag: 'CV',   colorHex: '#68BBF8' }),
        jack('out', 'cv',    'mod:gate (GAT)',    142, 'Gate tenuto (nota premuta)',       null, { side: 'right', x: 324, y: 142, edgeTag: 'GAT',  colorHex: '#7DE493' }),
        jack('out', 'cv',    'mod:vel (VEL)',     168, 'Velocity dinamica tasto',          null, { side: 'right', x: 324, y: 168, edgeTag: 'VEL',  colorHex: '#FF7575' })
      ]
    });

    const modMidiCtrl = comp({
      id: 'hw-midi-controller', category: 'MODULI', subfolder: 'MIDI & CV', nodeType: 'HardwareModule',
      portBadge: 'CTL', showVu: false, hideTabBtn: true,
      name: 'Controller MIDI Macro', sidebarTitle: 'Controller MIDI Macro',
      subtitle: '4 Fader Macro CV', hint: '4 Macro Fader CC mappabili verso qualsiasi manopola',
      colorHex: '#5F587A', width: 275, height: 165,
      moduleFunctionNote: 'Converte 4 potenziometri/fader Hardware MIDI Learn (CC 1..4) in 4 uscite CV modulari.',
      elements: [
        el('fader_h', 12, 48,  228, 22, 'Macro CC 1', 'Fader CC 1', { norm: 0.50, valueText: '50%', accentColor: '#FF9F64' }),
        el('fader_h', 12, 74,  228, 22, 'Macro CC 2', 'Fader CC 2', { norm: 0.50, valueText: '50%', accentColor: '#FF9F64' }),
        el('fader_h', 12, 100, 228, 22, 'Macro CC 3', 'Fader CC 3', { norm: 0.50, valueText: '50%', accentColor: '#FF9F64' }),
        el('fader_h', 12, 126, 228, 22, 'Macro CC 4', 'Fader CC 4', { norm: 0.50, valueText: '50%', accentColor: '#FF9F64' })
      ],
      rimJacks: [
        jack('out', 'cv', 'mod:cc1 (Macro CC 1)', 59,  'Uscita CV CC1', null, { side: 'right', x: 275, y: 59,  edgeTag: 'CC1', colorHex: '#FF9F64' }),
        jack('out', 'cv', 'mod:cc2 (Macro CC 2)', 85,  'Uscita CV CC2', null, { side: 'right', x: 275, y: 85,  edgeTag: 'CC2', colorHex: '#FF9F64' }),
        jack('out', 'cv', 'mod:cc3 (Macro CC 3)', 111, 'Uscita CV CC3', null, { side: 'right', x: 275, y: 111, edgeTag: 'CC3', colorHex: '#FF9F64' }),
        jack('out', 'cv', 'mod:cc4 (Macro CC 4)', 137, 'Uscita CV CC4', null, { side: 'right', x: 275, y: 137, edgeTag: 'CC4', colorHex: '#FF9F64' })
      ]
    });

    // 4. Effetti (tutti i 14 effetti reali di PresetCatalog.cpp + VST3 Effect Bridge)
    const allEffects = [
      fxCard('fx-filtro-svf', 'Filtri & EQ', 'State Variable Resonant Filter', 'Filtri & EQ (Faust)', 'SVF Resonant Zero-Delay Filter', '#3B7A6B', [
        { id: 'b0', label: 'Stadio Uscita & Mix', faustCode: 'Gain + Mix', colour: '#66A892',
          params: [{ key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true }, { key: 'mix', label: 'Mix', valueText: '100 %', norm: 1.0, isExposed: true }] },
        { id: 'b1', label: 'Filtro SVF ZDF 12dB', faustCode: 'LP / BP / HP ZDF', colour: '#3B7A6B',
          params: [{ key: 'cutoff', label: 'Cutoff', valueText: '1800 Hz', norm: 0.45, isExposed: true }, { key: 'res', label: 'Risonanza', valueText: '1.4', norm: 0.20, isExposed: true }, { key: 'mode', label: 'Modo', valueText: 'LP', norm: 0.0, isExposed: true }, { key: 'mod_wheel', label: 'Mod Wheel', valueText: '0 %', norm: 0.0, isExposed: true }] }
      ]),
      fxCard('fx-moog-ladder', 'Filtri & EQ', 'Transistor Ladder Filter 24dB', 'Filtri & EQ (Faust)', 'Vintage 4-Pole 24dB Moog Ladder', '#478978', [
        { id: 'b0', label: 'Uscita, Drive & Mix', faustCode: 'Vol + Drive + Mix', colour: '#569985',
          params: [{ key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true }, { key: 'drive', label: 'Drive', valueText: '6.0 dB', norm: 0.25, isExposed: true }, { key: 'mix', label: 'Mix', valueText: '100 %', norm: 1.0, isExposed: true }] },
        { id: 'b1', label: 'Moog Ladder 4-Poli', faustCode: '4-Pole Ladder Filter', colour: '#478978',
          params: [{ key: 'cutoff', label: 'Cutoff', valueText: '1200 Hz', norm: 0.35, isExposed: true }, { key: 'res', label: 'Risonanza', valueText: '45 %', norm: 0.45, isExposed: true }, { key: 'mod_wheel', label: 'Mod Wheel', valueText: '0 %', norm: 0.0, isExposed: true }] }
      ]),
      fxCard('fx-saturazione-soft', 'Dinamica & Saturazione', 'Tape Saturator & Overdrive', 'Dinamica (Faust)', 'Warm Triode Tube & Tape Saturation', '#569985', [
        { id: 'b0', label: 'Stadio Uscita & Mix', faustCode: 'Vol + Mix', colour: '#66A892',
          params: [{ key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true }, { key: 'mix', label: 'Mix', valueText: '100 %', norm: 1.0, isExposed: true }] },
        { id: 'b1', label: 'Saturatore a Nastro', faustCode: 'Soft Cubic Tape Saturation', colour: '#569985',
          params: [{ key: 'drive', label: 'Drive', valueText: '12 dB', norm: 0.33, isExposed: true }, { key: 'tone', label: 'Tono', valueText: '6500 Hz', norm: 0.65, isExposed: true }] }
      ]),
      fxCard('fx-bitcrush', 'Dinamica & Saturazione', 'Vintage Lofi Bitcrusher', 'Dinamica (Bespoke)', 'Digital Resolution & Downsample Degradation', '#64A592', [
        { id: 'b0', label: 'Stadio Uscita & Mix', faustCode: 'Vol + Mix', colour: '#66A892',
          params: [{ key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true }, { key: 'mix', label: 'Mix', valueText: '100 %', norm: 1.0, isExposed: true }] },
        { id: 'b1', label: 'Crush & Downsample', faustCode: 'Bit-depth & S&H Rate Reduce', colour: '#569985',
          params: [{ key: 'crush', label: 'Crush', valueText: '35 %', norm: 0.35, isExposed: true }, { key: 'downsample', label: 'Downsample', valueText: '15 %', norm: 0.15, isExposed: true }] }
      ]),
      fxCard('fx-autotune', 'Pitch & Glitch', 'Vocal Auto-Pitch Correction', 'Pitch & Glitch (DSP)', 'Real-Time Scale Quantization & Hard-Tune', '#5D9D88', [
        { id: 'b0', label: 'Stadio Uscita & Mix', faustCode: 'Vol + Mix', colour: '#66A892',
          params: [{ key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true }, { key: 'mix', label: 'Mix', valueText: '100 %', norm: 1.0, isExposed: true }] },
        { id: 'b1', label: 'Intonazione Vocale', faustCode: 'Autotalent Pitch Quantize', colour: '#569985',
          params: [{ key: 'speed', label: 'Velocita', valueText: '85 %', norm: 0.85, isExposed: true }, { key: 'scale', label: 'Scala', valueText: 'Crom.', norm: 0.0, isExposed: true }] }
      ]),
      fxCard('fx-shuffler', 'Pitch & Glitch', 'Buffer Shuffler & Beat Repeat', 'Pitch & Glitch (DSP)', 'Glitch Stutter, Slicing & Probabilistic Repeat', '#6EA994', [
        { id: 'b0', label: 'Stadio Uscita & Mix', faustCode: 'Vol + Mix', colour: '#66A892',
          params: [{ key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true }, { key: 'mix', label: 'Mix', valueText: '100 %', norm: 1.0, isExposed: true }] },
        { id: 'b1', label: 'Stutter & Griglia', faustCode: 'Tempo-Synced Slice Loop', colour: '#78B8A0',
          params: [{ key: 'grid', label: 'Griglia', valueText: '1/16', norm: 0.67, isExposed: true }, { key: 'repeats', label: 'Ripetiz.', valueText: '4 x', norm: 0.43, isExposed: true }, { key: 'chance', label: 'Probab.', valueText: '40 %', norm: 0.40, isExposed: true }] }
      ], { hasBpm: true }),
      fxCard('fx-chorus-bbd', 'Spazio & Modulazione', 'BBD Stereo Ensemble Chorus', 'Modulazione (Faust)', 'Bucket-Brigade Analog Chorus with Dual LFO', '#66A892', [
        { id: 'b0', label: 'Stadio Uscita & Mix', faustCode: 'Vol + Mix', colour: '#78B8A0',
          params: [{ key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true }, { key: 'mix', label: 'Mix', valueText: '50 %', norm: 0.50, isExposed: true }] },
        { id: 'b1', label: 'BBD Stereo Ensemble', faustCode: 'Dual LFO Modulated BBD', colour: '#66A892',
          params: [{ key: 'rate', label: 'Velocita', valueText: '1.25 Hz', norm: 0.25, isExposed: true }, { key: 'depth', label: 'Profond.', valueText: '65 %', norm: 0.65, isExposed: true }] }
      ]),
      fxCard('fx-eco-nastro', 'Spazio & Modulazione', 'Tape Echo & Ping-Pong Delay', 'Spazio (Faust)', 'Vintage Analogue Tape Delay with Flutter & Tone', '#78B8A0', [
        { id: 'b0', label: 'Stadio Uscita & Mix', faustCode: 'Vol + Mix', colour: '#66A892',
          params: [{ key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true }, { key: 'mix', label: 'Mix', valueText: '35 %', norm: 0.35, isExposed: true }] },
        { id: 'b1', label: 'Linea di Ritardo Nastro', faustCode: 'Tape Delay + LPF Feedback', colour: '#78B8A0',
          params: [{ key: 'time', label: 'Tempo', valueText: '380 ms', norm: 0.30, isExposed: true }, { key: 'fb', label: 'Feedback', valueText: '45 %', norm: 0.47, isExposed: true }] }
      ], { hasBpm: true }),
      fxCard('fx-riverbero-fdn', 'Spazio & Modulazione', 'Lush FDN Reverb', 'Spazio (Faust)', 'High-Density Feedback Delay Network Reverb', '#8AC4AE', [
        { id: 'b0', label: 'Stadio Uscita & Mix', faustCode: 'Vol + Mix', colour: '#66A892',
          params: [{ key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true }, { key: 'mix', label: 'Mix', valueText: '35 %', norm: 0.35, isExposed: true }] },
        { id: 'b1', label: 'Rete Diffusione FDN', faustCode: '8x8 Hadamard FDN Reverb', colour: '#8AC4AE',
          params: [{ key: 'room', label: 'Stanza', valueText: '75 %', norm: 0.75, isExposed: true }, { key: 'damp', label: 'Smorzam.', valueText: '40 %', norm: 0.40, isExposed: true }] }
      ]),
      fxCard('fx-ms20-acid', 'Filtri & EQ', 'MS-20 Sallen-Key Acid Filter', 'Filtri & EQ (DSP)', 'Dual HP+LP Sallen-Key Filter with Asymmetric Diode Clip', '#468776', [
        { id: 'b0', label: 'MS-20 Acid', faustCode: 'Dual Sallen-Key HP/LP', colour: '#3B7A6B',
          params: [
            { key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true },
            { key: 'mix', label: 'Mix', valueText: '100 %', norm: 1.0, isExposed: true },
            { key: 'cutoff_lp', label: 'Cutoff LP', valueText: '2200 Hz', norm: 0.48, isExposed: true },
            { key: 'cutoff_hp', label: 'Cutoff HP', valueText: '80 Hz', norm: 0.12, isExposed: true },
            { key: 'res', label: 'Peak/Res', valueText: '55 %', norm: 0.55, isExposed: true },
            { key: 'drive', label: 'Diode Drv', valueText: '8.0 dB', norm: 0.33, isExposed: true },
            { key: 'mod_wheel', label: 'Mod Wheel', valueText: '0 %', norm: 0.0, isExposed: true }
          ] }
      ]),
      fxCard('fx-formant-vowel', 'Filtri & EQ', 'Formant Vowel Morph Filter', 'Filtri & EQ (DSP)', 'Vocal Formant Bank A-E-I-O-U Morphing', '#589C8A', [
        { id: 'b0', label: 'Formant Morph', faustCode: 'Triple Bandpass Formant Bank', colour: '#3B7A6B',
          params: [
            { key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true },
            { key: 'mix', label: 'Mix', valueText: '100 %', norm: 1.0, isExposed: true },
            { key: 'vowel', label: 'Vocale', valueText: '25 %', norm: 0.25, isExposed: true },
            { key: 'shift', label: 'Shift', valueText: '0 st', norm: 0.50, isExposed: true },
            { key: 'res', label: 'Ris. Q', valueText: '10.0', norm: 0.35, isExposed: true },
            { key: 'drive', label: 'Drive', valueText: '4.0 dB', norm: 0.22, isExposed: true },
            { key: 'mod_wheel', label: 'Mod Wheel', valueText: '0 %', norm: 0.0, isExposed: true }
          ] }
      ]),
      fxCard('fx-comb-resonator', 'Filtri & EQ', 'Harmonic Comb Resonator', 'Filtri & EQ (DSP)', 'Tuned Modal String & Tube Resonator', '#78B8A0', [
        { id: 'b0', label: 'Comb Resonator', faustCode: 'Tuned Comb Filter Feedback', colour: '#78B8A0',
          params: [
            { key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true },
            { key: 'mix', label: 'Mix', valueText: '75 %', norm: 0.75, isExposed: true },
            { key: 'pitch', label: 'Pitch', valueText: '110 Hz', norm: 0.20, isExposed: true },
            { key: 'decay', label: 'Decay', valueText: '82 %', norm: 0.82, isExposed: true },
            { key: 'damp', label: 'Damping', valueText: '35 %', norm: 0.35, isExposed: true },
            { key: 'structure', label: 'Structure', valueText: '25 %', norm: 0.25, isExposed: true },
            { key: 'mod_wheel', label: 'Mod Wheel', valueText: '0 %', norm: 0.0, isExposed: true }
          ] }
      ]),
      fxCard('fx-soap-phaser', 'Spazio & Modulazione', 'Soap Stereo Analog Phaser', 'Modulazione (DaisySP)', 'Resonant Multi-Stage Allpass Phaser', '#66A892', [
        { id: 'b0', label: 'Soap Phaser', faustCode: 'DaisySP Stereo Phaser', colour: '#66A892',
          params: [
            { key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true },
            { key: 'mix', label: 'Mix', valueText: '70 %', norm: 0.70, isExposed: true },
            { key: 'freq', label: 'Freq', valueText: '850 Hz', norm: 0.32, isExposed: true },
            { key: 'bw', label: 'Larghez.', valueText: '350 Hz', norm: 0.22, isExposed: true },
            { key: 'rate', label: 'LFO Rate', valueText: '0.6 Hz', norm: 0.15, isExposed: true },
            { key: 'depth', label: 'Depth', valueText: '75 %', norm: 0.75, isExposed: true },
            { key: 'fb', label: 'Feedback', valueText: '45 %', norm: 0.50, isExposed: true }
          ] }
      ]),
      fxCard('fx-capacitor-tilt', 'Filtri & EQ', 'One-Knob Analog Tilt & DJ Filter', 'Filtri & EQ (DSP)', 'Sweep bipolare DJ LP <-> Neutro <-> HP', '#3B7A6B', [
        { id: 'b0', label: 'Capacitor Tilt', faustCode: 'Bipolar DJ Filter + Tilt', colour: '#3B7A6B',
          params: [
            { key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67, isExposed: true },
            { key: 'mix', label: 'Mix', valueText: '100 %', norm: 1.0, isExposed: true },
            { key: 'tilt', label: 'Tilt', valueText: '0 %', norm: 0.50, isExposed: true },
            { key: 'res', label: 'Risonanza', valueText: '30 %', norm: 0.30, isExposed: true },
            { key: 'drive', label: 'Warmth', valueText: '4.0 dB', norm: 0.22, isExposed: true },
            { key: 'mod_wheel', label: 'Mod Wheel', valueText: '0 %', norm: 0.0, isExposed: true }
          ] }
      ])
    ];

    const vstFxParams = [
      { key: 'vol',    label: 'Volume',  valueText: '1.00', norm: 0.67 },
      { key: 'mix',    label: 'Mix',     valueText: '1.00', norm: 1.00 },
      { key: 'macro1', label: 'Macro 1', valueText: '0.50', norm: 0.50 },
      { key: 'macro2', label: 'Macro 2', valueText: '0.50', norm: 0.50 },
      { key: 'macro3', label: 'Macro 3', valueText: '0.50', norm: 0.50 },
      { key: 'macro4', label: 'Macro 4', valueText: '0.50', norm: 0.50 }
    ];
    allEffects.push(comp({
      id: 'ext-vst3-fx', category: 'EFFETTI', subfolder: 'Plugin Esterni (VST3)', nodeType: 'NestedEffect', showVu: true,
      name: 'VST3 Effect Bridge', subtitle: 'Plugin Bridge VST3', hint: 'Ospita qualsiasi effetto .vst3 esterno con Macro CV',
      colorHex: '#4F798C', width: 420, height: 214,
      moduleFunctionNote: 'Ospita un effetto VST3 esterno con GUI nativa, mix parallelo, 4 Macro CV e MIDI Sidechain.',
      elements: [
        el('hub_combo', 14, 44, 392, 22, 'VST3 FX Bridge — Seleziona .vst3 / Apri GUI', 'Sceglie plugin VST3 ed apre finestra nativa', { fillColor: '#F3ECDC' }),
        ...hubKnobs(vstFxParams, 420, 34, 12, 72, '#4F798C', { knobH: 88, compact: true })
      ],
      rimJacks: stdFxJacks(420, 214, vstFxParams, 34, 12, { isVst3: true })
    }));

    // 5. Stage 14 + Buddy + Sequencer + Mixer + Lua (esatte geometrie CanvasGraph & CanvasStage14Modules)
    const harmParams = [
      { key: 'sens',  label: 'Memoria',  valueText: '70%',     norm: 0.70 },
      { key: 'harm',  label: 'Voicing',  valueText: 'Drop-2',  norm: 0.33 },
      { key: 'quant', label: 'Attraz.',  valueText: '85%',     norm: 0.85 }
    ];
    const buddyHarmBrain = comp({
      id: 'util-harmonic-brain', category: 'BUDDY', subfolder: 'Armonia & Accordi', showVu: true,
      name: 'Harmonic Brain (Helio)', subtitle: 'Analisi Tonale & 4 Accordi Consigliati',
      hint: 'Analisi Tonale Krumhansl-Schmuckler con suggerimenti armonici',
      colorHex: '#C88B4B', width: 420, height: 290,
      moduleFunctionNote: 'Stage 14 Harmonic Director: ascolta note/accordi, mostra profili di tonalita\' e propone 4 accordi next-chord su Griglia & Tastiera.',
      elements: [
        el('lcd', 16, 44, 210, 38, 'TONALITA: C Maggiore', 'Centro tonale rilevato o fissato manualmente'),
        el('btn_action', 236, 44, 44, 18, 'AUTO', 'Auto key detect', { fillColor: '#8FB996' }),
        el('btn_action', 284, 44, 54, 18, 'PASS', 'Modalita pass-through', { fillColor: '#5FB7D4' }),
        el('btn_action', 236, 65, 102, 17, 'RESET MEMORIA', 'Svuota istogramma pitch', { fillColor: '#E76F6F' }),
        el('lcd', 16, 92, 388, 40, 'C  C#  D  D#  E  F  F#  G  G#  A  A#  B  (Histogram)', '12 Pitch Class live'),
        el('hub_chord_pads', 16, 142, 388, 44, 'Accordi Suggeriti', '4 accordi consigliati da iniettare o riprodurre', { items: ['I C maj7', 'vi Am7', 'IV F maj7', 'V G7'] }),
        el('knob_md', 16,  196, 62, 76, 'Memoria', 'Memoria Krumhansl', { valueText: '70%', norm: 0.70, accentColor: '#C88B4B' }),
        el('knob_md', 84,  196, 62, 76, 'Voicing', 'Tipo voicing accordi', { valueText: 'Drop-2', norm: 0.33, accentColor: '#C88B4B' }),
        el('knob_md', 152, 196, 62, 76, 'Attraz.', 'Forza quantizzazione CV', { valueText: '85%', norm: 0.85, accentColor: '#C88B4B' }),
        el('scope',   222, 198, 182, 72, 'Tensione Armonica Live', 'Indicatore cadenza e tensione armonica')
      ],
      rimJacks: [
        jack('in',  'midi', 'midi:in (Note)',     40,  'Note MIDI in analisi',         null, { side: 'left', y: 40,  colorHex: '#CCA8F9' }),
        jack('in',  'trig', 'trigger:in (Step)',  76,  'Trigger avanzamento accordo',   null, { side: 'left', y: 76,  colorHex: '#FF7A18' }),
        jack('in',  'cv',   'mod:in (Tension CV)',112, 'Modulazione tensione armonica', null, { side: 'left', y: 112, colorHex: '#68BBF8' }),
        jack('in',  'sync', 'sync:chord (Sync)',  148, 'Sync Accordo esterno',         null, { side: 'left', y: 148, colorHex: '#34A853' }),
        jack('out', 'sync', 'sync:chord (Out)',   40,  'Esporta accordo quantizzato',   null, { side: 'right', x: 420, y: 40,  colorHex: '#34A853' }),
        jack('out', 'midi', 'midi:out (Harmony)', 76,  'Accordo armonizzato MIDI',      null, { side: 'right', x: 420, y: 76,  colorHex: '#CCA8F9' }),
        jack('out', 'trig', 'trigger:out (Chord)',112, 'Impulso cambio accordo',        null, { side: 'right', x: 420, y: 112, colorHex: '#FF7A18' }),
        jack('out', 'cv',   'mod:out (Root CV)',  148, 'CV tonica rilevata',            null, { side: 'right', x: 420, y: 148, colorHex: '#60D892' }),
        jack('out', 'cv',   'mod:tension (Tens)', 184, 'Tensione cadenza 0..1',         null, { side: 'right', x: 420, y: 184, colorHex: '#FF9F64' }),
        jack('in',  'cv',   'param:direct.sens (Memoria)', 47,  'CV Memoria',  null, { side: 'bottom', x: 47,  y: 290, colorHex: '#A09B91' }),
        jack('in',  'cv',   'param:direct.harm (Voicing)', 115, 'CV Voicing',  null, { side: 'bottom', x: 115, y: 290, colorHex: '#A09B91' }),
        jack('in',  'cv',   'param:direct.quant (Attraz.)',183, 'CV Attraz.',  null, { side: 'bottom', x: 183, y: 290, colorHex: '#A09B91' })
      ]
    });

    const buddyClockedMaster = comp({
      id: 'util-clocked-master', category: 'BUDDY', subfolder: 'Sequencer & Ritmo', showVu: false,
      name: 'Clock Divider (3 Canali)', subtitle: 'Divisore Clock Sample-Accurate & Swing',
      hint: 'Divisore / Moltiplicatore di clock a 3 uscite indipendenti',
      colorHex: '#F5CB58', width: 348, height: 252,
      moduleFunctionNote: 'Stage 14 Master Clock: genera BPM globale e 3 divisioni indipendenti (/2, x1, x4) con uscita Swing e Reset.',
      elements: [
        el('btn_action', 16,  44, 70, 36, '▶ RUN',  'Start/Stop clock', { fillColor: '#8FB996' }),
        el('btn_action', 92,  44, 44, 36, 'RST',    'Reset fase 0',     { fillColor: '#E76F6F' }),
        el('lcd',        142, 44, 188, 36, '-  120.0 BPM  +', 'Tempo principale BPM'),
        el('knob_md',    18,  100, 66, 80, 'BPM',   'Velocita master clock', { valueText: '120 BPM', norm: 0.33, accentColor: '#F5CB58' }),
        el('knob_md',    90,  100, 66, 80, 'Swing', 'Micro-swing percentuale', { valueText: '0%', norm: 0.0, accentColor: '#F5CB58' }),
        el('hub_out_row', 168, 94,  162, 34, 'CH1:  x 1 (Quarter)', 'Divisore 1', { accentColor: '#FF7A18', hintText: '< / >' }),
        el('hub_out_row', 168, 136, 162, 34, 'CH2:  x 2 (Eighth)',  'Divisore 2', { accentColor: '#FF7A18', hintText: '< / >' }),
        el('hub_out_row', 168, 178, 162, 34, 'CH3:  x 4 (16th)',    'Divisore 3', { accentColor: '#FF7A18', hintText: '< / >' })
      ],
      rimJacks: [
        jack('in',  'trig', 'trigger:in (Run/Sync)', 52,  'Clock / Run esterno', null, { side: 'left', y: 52, colorHex: '#FF7A18' }),
        jack('out', 'sync', 'sync:bpm (BPM Bus)',   40,  'Trasmette BPM a tutti i sequencer', null, { side: 'right', x: 348, y: 40,  colorHex: '#F5CB58' }),
        jack('out', 'trig', 'trigger:div1 (CH1)',   74,  'Trigger divisione 1', null, { side: 'right', x: 348, y: 74,  colorHex: '#FF7A18' }),
        jack('out', 'trig', 'trigger:div2 (CH2)',   108, 'Trigger divisione 2', null, { side: 'right', x: 348, y: 108, colorHex: '#FF7A18' }),
        jack('out', 'trig', 'trigger:div3 (CH3)',   142, 'Trigger divisione 3', null, { side: 'right', x: 348, y: 142, colorHex: '#FF7A18' }),
        jack('out', 'trig', 'trigger:reset (RST)',  176, 'Impulso Reset fine battuta', null, { side: 'right', x: 348, y: 176, colorHex: '#FF7A18' }),
        jack('out', 'cv',   'mod:out (Ramp Phase)', 210, 'Fase rampa lineare 0..1', null, { side: 'right', x: 348, y: 210, colorHex: '#F5CB58' }),
        jack('in',  'cv',   'param:direct.bpm (BPM)',    51,  'CV BPM',   null, { side: 'bottom', x: 51,  y: 252, colorHex: '#A09B91' }),
        jack('in',  'cv',   'param:direct.swing (Swing)',123, 'CV Swing', null, { side: 'bottom', x: 123, y: 252, colorHex: '#A09B91' })
      ]
    });

    const buddyPhraseDirector = comp({
      id: 'util-phrase-director', category: 'BUDDY', subfolder: 'Composizione & Tracce', showVu: true,
      name: 'Phrase-Seq Song Director', subtitle: 'Regia Struttura Brano a Blocchi & Scene',
      hint: 'Sequenza a blocchi (Intro/Verse/Chorus/Drop) con switching audio live',
      colorHex: '#C88B4B', width: 470, height: 256,
      moduleFunctionNote: 'Stage 14 Song Director: orchestra 2-8 blocchi canzone con cambio scena audio (audio:blk0..3), sync accordi e trigger sezione.',
      elements: [
        el('btn_action', 16, 44, 60, 28, '▶ PLAY', 'Avvia sequenza blocchi', { fillColor: '#8FB996' }),
        el('btn_action', 80, 44, 38, 28, 'RST',    'Torna blocco 1', { fillColor: '#E9B949' }),
        el('btn_action', 122, 44, 40, 28, '4/4',   'Metro battuta',  { fillColor: '#F3ECDC' }),
        el('btn_action', 166, 44, 46, 28, 'LOOP',  'Loop infinito',  { fillColor: '#5FB7D4' }),
        el('lcd',        218, 44, 178, 28, 'BLOCCO 1: A (Intro)', 'Stato sezione attiva'),
        el('btn_action', 402, 44, 24, 28, '-',     'Rimuovi blocco', { fillColor: '#E76F6F' }),
        el('btn_action', 430, 44, 24, 28, '+',     'Aggiungi blocco',{ fillColor: '#8FB996' }),
        el('knob_md',    18,  98, 66, 82, 'BPM',   'Tempo Song Director', { valueText: '120 BPM', norm: 0.33, accentColor: '#C88B4B' }),
        el('hub_phrase_grid', 94, 98, 360, 118, 'Blocchi A / B / C / D', '4 blocchi audio commutabili', { items: ['A Intro', 'B Verse', 'C Chorus', 'D Drop'] })
      ],
      rimJacks: [
        jack('in',  'sync', 'sync:bpm (BPM)',      52, 'Clock BPM sync',         null, { side: 'left', y: 52, colorHex: '#F5CB58' }),
        jack('in',  'trig', 'trigger:in (Next)',   92, 'Trigger prossimo blocco', null, { side: 'left', y: 92, colorHex: '#FF7A18' }),
        jack('out', 'sync', 'sync:chord (Chord)',  42, 'Accordo del blocco',      null, { side: 'right', x: 470, y: 42,  colorHex: '#34A853' }),
        jack('out', 'sync', 'sync:bpm (BPM)',      78, 'BPM della sezione',       null, { side: 'right', x: 470, y: 78,  colorHex: '#F5CB58' }),
        jack('out', 'trig', 'trigger:section',     114,'Trigger cambio blocco',   null, { side: 'right', x: 470, y: 114, colorHex: '#FF7A18' }),
        jack('out', 'trig', 'trigger:bar',         150,'Trigger ogni battuta',    null, { side: 'right', x: 470, y: 150, colorHex: '#FF7A18' }),
        jack('out', 'cv',   'mod:out (Progress)',  186,'Avanzamento 0..1 blocco', null, { side: 'right', x: 470, y: 186, colorHex: '#7DE493' }),
        jack('out', 'audio','audio:out (Sum OUT)', 222,'Audio mix del blocco attivo', null, { side: 'right', x: 470, y: 222, colorHex: '#FCFAF2' }),
        jack('in',  'cv',   'param:direct.bpm (BPM)', 51, 'CV BPM', null, { side: 'bottom', x: 51, y: 256, colorHex: '#A09B91' }),
        ...[0, 1, 2, 3].map(bi => {
          const cx = Math.round(94 + (bi + 0.5) * 90);
          return jack('in', 'audio', `audio:blk${bi} (Blocco ${String.fromCharCode(65 + bi)})`, cx, `Audio per Blocco ${bi + 1}`, null, {
            side: 'bottom', x: cx, y: 256, edgeTag: String.fromCharCode(65 + bi), colorHex: '#FCFAF2'
          });
        })
      ]
    });

    // Mixer Canzone (CanvasGraph.cpp 1447..1467: 440 x 240, ch1..4 + Master Vol)
    const songMixer = comp({
      id: 'node-song-mixer', category: 'BUDDY', subfolder: 'Composizione & Tracce', nodeType: 'SongMixer', showVu: true, hideTabBtn: true,
      name: 'Song Part Mixer', subtitle: 'Arrangiamento Canzone & Sommatore',
      hint: 'Mixer multi-traccia con sezioni espandibili e somma MiMO',
      colorHex: '#8FB996', width: 440, height: 240,
      moduleFunctionNote: 'Mixer song a 4 canali parte (Intro, Verse, Chorus, Drop) + somma diretta MiMO Core.',
      elements: [
        ...['Part A (Intro)', 'Part B (Verse)', 'Part C (Chorus)', 'Part D (Drop)'].map((lbl, idx) =>
          el('fader_v', 10 + idx * 92, 54, 80, 166, lbl, `Livello ${lbl}`, { norm: [0.67, 0.67, 0.63, 0.60][idx], accentColor: '#8FB996' })
        ),
        el('knob_lg', 376, 86, 56, 82, 'Master', 'Master Vol Mixer', { valueText: '1.00', norm: 0.67, accentColor: '#8FB996' })
      ],
      rimJacks: [
        jack('in', 'audio', 'audio:mimo (Somma MiMO)', 80, 'Ingresso stereo da MiMO Core', null, { side: 'left', y: 80, edgeTag: 'MIMO', colorHex: '#FCFAF2' }),
        ...[0, 1, 2, 3].map(idx => {
          const cx = Math.round(10 + idx * 92 + 43);
          return jack('in', 'audio', `audio:ch${idx + 1} (Part ${String.fromCharCode(65 + idx)})`, cx, `Ingresso Canale ${idx + 1}`, null, {
            side: 'bottom', x: cx, y: 240, edgeTag: `CH${idx + 1}`, colorHex: '#FCFAF2'
          });
        }),
        jack('out', 'audio', 'audio:out (Mix OUT)', 120, 'Uscita stereo verso Master Out', null, { side: 'right', x: 440, y: 120, colorHex: '#FCFAF2' })
      ]
    });

    const trackParams = [
      { key: 'vol',   label: 'Volume', valueText: '1.00', norm: 0.67 },
      { key: 'bpm',   label: 'BPM',    valueText: '120',  norm: 0.40 },
      { key: 'swing', label: 'Swing',  valueText: '15 %', norm: 0.15 }
    ];
    const modTrackNode = comp({
      id: 'track-node', category: 'BUDDY', subfolder: 'Composizione & Tracce', nodeType: 'HardwareModule', showVu: true,
      name: 'Traccia Canzone / Pattern', sidebarTitle: 'Traccia Canzone',
      subtitle: 'Sequencer 8-Step & Hub Strumenti', hint: 'Traccia polifonica rinominabile',
      colorHex: '#8C583A', width: 285, height: 215,
      moduleFunctionNote: 'Traccia autonoma a 8 step collegabile a qualsiasi strumento o percussione.',
      elements: [
        el('hub_step_bars', 14, 46, 257, 68, 'Pattern 8-Step Traccia', 'Step attivi della traccia'),
        ...hubKnobs(trackParams, 285, 22, 22, 124, '#8C583A')
      ],
      rimJacks: [
        jack('in',  'trig', 'trigger:in (Step)',  28,  'Clock esterno', null, { side: 'left', y: 28, colorHex: '#FF7A18' }),
        jack('in',  'sync', 'sync:bpm (BPM)',     56,  'Sync BPM',      null, { side: 'left', y: 56, colorHex: '#F5CB58' }),
        jack('in',  'sync', 'sync:steps (Steps)', 84,  'Sync Passi',    null, { side: 'left', y: 84, colorHex: '#CCA8F9' }),
        jack('out', 'trig', 'trigger:out (Gate)', 44,  'Trigger passi', null, { side: 'right', x: 285, y: 44, colorHex: '#FF7A18' }),
        jack('out', 'cv',   'mod:out (Pitch CV)', 72,  'Pitch CV',      null, { side: 'right', x: 285, y: 72, colorHex: '#68BBF8' }),
        ...knobParamPins(trackParams, 285, 215, 22, 22, 'direct')
      ]
    });

    const gridsParams = [
      { key: 'vol',     label: 'Volume',  valueText: '1.00', norm: 0.67 },
      { key: 'bpm',     label: 'BPM',     valueText: '120',  norm: 0.40 },
      { key: 'map_x',   label: 'Mappa X', valueText: '35 %', norm: 0.35 },
      { key: 'map_y',   label: 'Mappa Y', valueText: '40 %', norm: 0.40 },
      { key: 'density', label: 'Densita', valueText: '65 %', norm: 0.65 },
      { key: 'chaos',   label: 'Caos',    valueText: '15 %', norm: 0.15 },
      { key: 'tone',    label: 'Timbro',  valueText: '50 %', norm: 0.50 },
      { key: 'decay',   label: 'Decay',   valueText: '55 %', norm: 0.50 }
    ];
    const buddyGrids = comp({
      id: 'buddy-grids', category: 'BUDDY', subfolder: 'Buddy Companion', showVu: true,
      name: 'Grids Topographic Drummer', subtitle: 'Pattern Drum Organico 2D (Mutable)',
      hint: 'Mappa ritmica 2D BD/SD/HH con Densita e Caos', colorHex: '#A66C3C', width: 390, height: 215,
      moduleFunctionNote: 'Genera pattern ritmici BD/SD/HH esplorando una mappa topografica X/Y continua.',
      elements: hubKnobs(gridsParams, 390, 36, 18, 66, '#A66C3C', { compact: true }),
      rimJacks: [
        jack('in', 'trig', 'trigger:in (Trig)',   28,  'Step/Reset esterno', null, { side: 'left', y: 28,  colorHex: '#FF7A18' }),
        jack('in', 'sync', 'sync:bpm (BPM)',      56,  'Clock BPM',          null, { side: 'left', y: 56,  colorHex: '#F5CB58' }),
        jack('in', 'sync', 'sync:steps (Steps)',  84,  'Passi pattern',      null, { side: 'left', y: 84,  colorHex: '#CCA8F9' }),
        jack('in', 'sync', 'sync:chord (Chord)',  112, 'Accordo Sync',       null, { side: 'left', y: 112, colorHex: '#34A853' }),
        jack('out','audio','audio:out (Audio)',   24,  'Audio drum interno', null, { side: 'right', x: 390, y: 24,  colorHex: '#FCFAF2' }),
        jack('out','trig', 'trigger:kick',        54,  'Trigger Kick BD',    null, { side: 'right', x: 390, y: 54,  edgeTag: 'BD',  colorHex: '#FF7A18' }),
        jack('out','trig', 'trigger:snare',       84,  'Trigger Snare SD',   null, { side: 'right', x: 390, y: 84,  edgeTag: 'SD',  colorHex: '#FF7A18' }),
        jack('out','trig', 'trigger:hat',         114, 'Trigger HiHat HH',   null, { side: 'right', x: 390, y: 114, edgeTag: 'HH',  colorHex: '#FF7A18' }),
        jack('out','cv',   'mod:accent (Accent)', 144, 'CV Accento ritmico', null, { side: 'right', x: 390, y: 144, edgeTag: 'ACC', colorHex: '#68BBF8' }),
        ...knobParamPins(gridsParams, 390, 215, 36, 18, 'direct')
      ]
    });

    const marblesParams = [
      { key: 'vol',    label: 'Volume',  valueText: '1.00', norm: 0.67 },
      { key: 'bpm',    label: 'BPM',     valueText: '120',  norm: 0.40 },
      { key: 'dejavu', label: 'Deja Vu', valueText: '85 %', norm: 0.85 },
      { key: 'length', label: 'Passi',   valueText: '8',    norm: 0.47 },
      { key: 'spread', label: 'Ottave',  valueText: '2',    norm: 0.33 },
      { key: 'scale',  label: 'Scala',   valueText: '3',    norm: 0.75 },
      { key: 'timbre', label: 'Timbro',  valueText: '45 %', norm: 0.45 },
      { key: 'decay',  label: 'Decay',   valueText: '50 %', norm: 0.44 }
    ];
    const buddyMarbles = comp({
      id: 'buddy-marbles', category: 'BUDDY', subfolder: 'Buddy Companion', showVu: true,
      name: 'Marbles Melodic Companion', subtitle: 'Generatore Melodico Deja Vu (Mutable)',
      hint: 'Registro a scorrimento probabilistico con Deja Vu loop lock', colorHex: '#BF8446', width: 390, height: 215,
      moduleFunctionNote: 'Genera linee melodiche pseudo-casuali fissabili in loop tramite Deja Vu.',
      elements: hubKnobs(marblesParams, 390, 36, 18, 66, '#BF8446', { compact: true }),
      rimJacks: [
        jack('in', 'trig', 'trigger:in (Trig)',   28,  'Clock trigger',  null, { side: 'left', y: 28,  colorHex: '#FF7A18' }),
        jack('in', 'sync', 'sync:bpm (BPM)',      56,  'BPM Sync',       null, { side: 'left', y: 56,  colorHex: '#F5CB58' }),
        jack('in', 'sync', 'sync:steps (Steps)',  84,  'Passi Deja Vu',  null, { side: 'left', y: 84,  colorHex: '#CCA8F9' }),
        jack('in', 'sync', 'sync:chord (Chord)',  112, 'Quantizza Chord',null, { side: 'left', y: 112, colorHex: '#34A853' }),
        jack('out','audio','audio:out (Audio)',   24,  'Sintesi interna', null, { side: 'right', x: 390, y: 24,  colorHex: '#FCFAF2' }),
        jack('out','midi', 'midi:out (MIDI)',     54,  'Note MIDI',      null, { side: 'right', x: 390, y: 54,  colorHex: '#CCA8F9' }),
        jack('out','trig', 'trigger:out (TRIG)',  84,  'Trigger nota',   null, { side: 'right', x: 390, y: 84,  colorHex: '#FF7A18' }),
        jack('out','cv',   'cv:pitch (Pitch CV)', 114, 'CV Pitch',       null, { side: 'right', x: 390, y: 114, colorHex: '#68BBF8' }),
        jack('out','cv',   'mod:gate (Gate)',     144, 'Gate nota',      null, { side: 'right', x: 390, y: 144, colorHex: '#7DE493' }),
        ...knobParamPins(marblesParams, 390, 215, 36, 18, 'direct')
      ]
    });

    const stochasParams = [
      { key: 'vol',    label: 'Volume',  valueText: '1.00',    norm: 0.67 },
      { key: 'bpm',    label: 'BPM',     valueText: '120',     norm: 0.40 },
      { key: 'steps',  label: 'Passi',   valueText: '16',      norm: 1.00 },
      { key: 'prob',   label: 'Probab.', valueText: '85 %',    norm: 0.85 },
      { key: 'swing',  label: 'Swing',   valueText: '15 %',    norm: 0.15 },
      { key: 'cutoff', label: 'Filtro',  valueText: '2400 Hz', norm: 0.48 },
      { key: 'decay',  label: 'Decay',   valueText: '50 %',    norm: 0.44 }
    ];
    const buddyStochas = comp({
      id: 'buddy-stochas', category: 'BUDDY', subfolder: 'Buddy Companion', showVu: true,
      name: 'Stochas Polyrhythmic Sequencer', subtitle: 'Sequencer Probabilistico (Surge)',
      hint: 'Sequenze poliritmiche probabilistiche con Swing & Bias', colorHex: '#BF804D', width: 355, height: 215,
      moduleFunctionNote: 'Sequencer probabilistico Surge/Stochas con controllo densita, bias e gate.',
      elements: hubKnobs(stochasParams, 355, 36, 18, 66, '#BF804D', { compact: true }),
      rimJacks: [
        jack('in', 'trig', 'trigger:in (Trig)',   28,  'Trigger esterno', null, { side: 'left', y: 28,  colorHex: '#FF7A18' }),
        jack('in', 'sync', 'sync:bpm (BPM)',      56,  'BPM Sync',       null, { side: 'left', y: 56,  colorHex: '#F5CB58' }),
        jack('in', 'sync', 'sync:steps (Steps)',  84,  'Passi Sync',     null, { side: 'left', y: 84,  colorHex: '#CCA8F9' }),
        jack('in', 'sync', 'sync:chord (Chord)',  112, 'Chord Sync',     null, { side: 'left', y: 112, colorHex: '#34A853' }),
        jack('out','audio','audio:out (Audio)',   24,  'Synth interno',  null, { side: 'right', x: 355, y: 24,  colorHex: '#FCFAF2' }),
        jack('out','midi', 'midi:out (MIDI)',     54,  'Note MIDI',      null, { side: 'right', x: 355, y: 54,  colorHex: '#CCA8F9' }),
        jack('out','trig', 'trigger:out (TRIG)',  84,  'Trigger',        null, { side: 'right', x: 355, y: 84,  colorHex: '#FF7A18' }),
        jack('out','cv',   'cv:pitch (Pitch CV)', 114, 'CV Pitch',       null, { side: 'right', x: 355, y: 114, colorHex: '#68BBF8' }),
        jack('out','cv',   'mod:gate (Gate)',     144, 'Gate',           null, { side: 'right', x: 355, y: 144, colorHex: '#7DE493' }),
        ...knobParamPins(stochasParams, 355, 215, 36, 18, 'direct')
      ]
    });

    const parsiParams = [
      { key: 'vol',    label: 'Volume',   valueText: '1.00', norm: 0.67 },
      { key: 'bpm',    label: 'BPM',      valueText: '120',  norm: 0.40 },
      { key: 'motion', label: 'Fluidita', valueText: '90 %', norm: 0.90 },
      { key: 'type',   label: 'Stile',    valueText: 'Neo',  norm: 0.33 },
      { key: 'spread', label: 'Voicing',  valueText: 'Close',norm: 0.00 },
      { key: 'tone',   label: 'Colore',   valueText: '45 %', norm: 0.45 }
    ];
    const buddyParsimonious = comp({
      id: 'buddy-parsimonious', category: 'BUDDY', subfolder: 'Buddy Companion', showVu: true,
      name: 'Parsimonious Chord Machine', subtitle: 'Voice-Leading Armonie Neo-Riemanniane',
      hint: 'Transizioni accordi fluide (P, L, R) senza salti paralleli', colorHex: '#D09455', width: 330, height: 205,
      moduleFunctionNote: 'Conduzione voci parsimoniosa su cerchio Neo-Riemanniano.',
      elements: hubKnobs(parsiParams, 330, 36, 18, 66, '#D09455', { compact: true }),
      rimJacks: [
        jack('in', 'sync', 'sync:bpm (BPM)',      56,  'BPM Sync',    null, { side: 'left', y: 56,  colorHex: '#F5CB58' }),
        jack('in', 'sync', 'sync:steps (Steps)',  84,  'Passi Sync',  null, { side: 'left', y: 84,  colorHex: '#CCA8F9' }),
        jack('in', 'sync', 'sync:chord (Chord)',  112, 'Chord Input', null, { side: 'left', y: 112, colorHex: '#34A853' }),
        jack('in', 'trig', 'trigger:in (Trig)',   28,  'Next chord',  null, { side: 'left', y: 28,  colorHex: '#FF7A18' }),
        jack('out','audio','audio:out (Audio)',   24,  'Pad interno', null, { side: 'right', x: 330, y: 24,  colorHex: '#FCFAF2' }),
        jack('out','midi', 'midi:out (MIDI)',     54,  'Accordi MIDI',null, { side: 'right', x: 330, y: 54,  colorHex: '#CCA8F9' }),
        jack('out','trig', 'trigger:out (TRIG)',  84,  'Impulso chord',null,{ side: 'right', x: 330, y: 84,  colorHex: '#FF7A18' }),
        jack('out','cv',   'mod:chord (Chord CV)',114, 'CV Tonica/Chord',null,{side:'right', x: 330, y: 114, colorHex: '#CCA8F9' }),
        ...knobParamPins(parsiParams, 330, 205, 36, 18, 'direct')
      ]
    });

    const stepSeqParams = [
      { key: 'bpm',   label: 'BPM',   valueText: '120',  norm: 0.40 },
      { key: 'steps', label: 'Passi', valueText: '16',   norm: 1.00 },
      { key: 'swing', label: 'Swing', valueText: '15 %', norm: 0.15 },
      { key: 'gate',  label: 'Gate',  valueText: '55 %', norm: 0.53 }
    ];
    const arpParams = [
      { key: 'bpm',     label: 'Rate BPM', valueText: '120',  norm: 0.40 },
      { key: 'mode',    label: 'Modo Arp', valueText: 'Up',   norm: 0.00 },
      { key: 'octaves', label: 'Ottave',   valueText: '2',    norm: 0.50 }
    ];
    const chordGenParams = [
      { key: 'vol',    label: 'Volume',  valueText: '1.00', norm: 0.67 },
      { key: 'root',   label: 'Tonica',  valueText: 'C',    norm: 0.00 },
      { key: 'type',   label: 'Accordo', valueText: 'Min7', norm: 0.40 },
      { key: 'spread', label: 'Spread',  valueText: '35 %', norm: 0.35 }
    ];
    const scaleParams = [
      { key: 'scale',   label: 'Scala',  valueText: 'Maggiore', norm: 0.00 },
      { key: 'root',    label: 'Tonica', valueText: 'C',        norm: 0.00 },
      { key: 'octaves', label: 'Ottave', valueText: '2',        norm: 0.33 }
    ];
    const envFollowerParams = [
      { key: 'gain',    label: 'Sensib.',  valueText: '1.0 x',  norm: 0.25 },
      { key: 'attack',  label: 'Attacco',  valueText: '10 ms',  norm: 0.10 },
      { key: 'release', label: 'Rilascio', valueText: '120 ms', norm: 0.15 }
    ];
    const lfoParams = [
      { key: 'rate',  label: 'Velocita', valueText: '0.7 Hz', norm: 0.25 },
      { key: 'wave',  label: 'Forma',    valueText: 'Sine',   norm: 0.00 },
      { key: 'depth', label: 'Ampiezza', valueText: '80 %',   norm: 0.80 }
    ];
    const looperParams = [
      { key: 'vol',      label: 'Volume',  valueText: '1.00',  norm: 0.67 },
      { key: 'feedback', label: 'Overdub', valueText: '85 %',  norm: 0.85 },
      { key: 'mix',      label: 'Mix',     valueText: '100 %', norm: 1.00 }
    ];
    const luaParams = [
      { key: 'p1',    label: 'Param 1', valueText: '0.50', norm: 0.50 },
      { key: 'p2',    label: 'Param 2', valueText: '0.50', norm: 0.50 },
      { key: 'p3',    label: 'Param 3', valueText: '0.50', norm: 0.50 },
      { key: 'p4',    label: 'Param 4', valueText: '0.50', norm: 0.50 },
      { key: 'cv_in', label: 'CV In',   valueText: '0.00', norm: 0.00 }
    ];

    const midiKbdSynthParams = [...vstInstParams];

    return [
      // ==================== MODULI ====================
      modRockPi,
      modMaster,
      modSubmaster,
      modEye,
      modBrows,
      modEyes,
      modSmile,
      modMustache,
      modBody,
      modGestHands,
      modGestFace,
      modGestBody,
      modGestSocial,
      modDrum,
      modMic,
      modMidiKbd,
      modMidiCtrl,

      // ==================== STRUMENTI ====================
      comp({
        id: 'ins-bank-all', category: 'STRUMENTI', subfolder: 'Banco Universale', showVu: true,
        name: 'ALL SOUND BANK (200+ Suoni)', sidebarTitle: 'ALL SOUND BANK',
        subtitle: 'MiMO Universal SF2 • 14 Categorie', hint: 'Tutte le 14 categorie SF2 con manopole Categoria & Strumento modulabili',
        colorHex: '#3E689A', width: 404, height: 226,
        moduleFunctionNote: 'Carica qualsiasi strumento del banco universale SF2 o un .sf2 custom esterno.',
        elements: [
          el('hub_combo', 14, 58, 376, 21, 'BANK: 01 Piano • Preset #01 Acoustic Grand', 'Selettore Categoria/Strumento & .sf2 esterno', { fillColor: '#F3ECDC' }),
          ...hubKnobs(bankAllParams, 404, 42, 18, 88, '#3E689A', { compact: true })
        ],
        rimJacks: stdInstJacks(404, 226, bankAllParams, 42, 18)
      }),

      ...sf2Categories,

      comp({
        id: 'ins-felt-piano', category: 'STRUMENTI', subfolder: 'Sintesi Fisica & Drum DSP', showVu: true,
        name: 'Warm Felt Piano', subtitle: 'Sintesi Fisica (Faust)', hint: 'Pianoforte Verticale Intimo con Smorzamento in Feltro',
        colorHex: '#C95A42', width: 295, height: 195,
        moduleFunctionNote: 'Sintesi fisica Faust con cutoff martelletti in feltro e decadimento risonante.',
        innerBlocks: [
          { id: 'b0', label: 'Stadio Uscita', faustCode: 'VCA & Limiter', colour: '#C95A42', params: [{ key: 'vol', label: 'Volume', valueText: '1.00', norm: 0.67, isExposed: true }] },
          { id: 'b1', label: 'Corde & Martelletti', faustCode: 'Karplus-Felt Resonator', colour: '#D67248', params: [{ key: 'cutoff', label: 'Cutoff', valueText: '3600 Hz', norm: 0.56, isExposed: true }, { key: 'decay', label: 'Decay', valueText: '1.35 s', norm: 0.32, isExposed: true }] }
        ],
        elements: hubKnobs(feltParams, 295, 36, 18, 66, '#C95A42'),
        rimJacks: stdInstJacks(295, 195, feltParams, 36, 18)
      }),

      comp({
        id: 'ins-synth-va', category: 'STRUMENTI', subfolder: 'Sintesi Fisica & Drum DSP', showVu: true,
        name: 'PolyBLEP Analog Synth', subtitle: 'Sintetizzatore (Faust)', hint: 'Sintetizzatore Sottrattivo Dual-Oscillator Lead & Bass',
        colorHex: '#D67248', width: 295, height: 195,
        moduleFunctionNote: 'Oscillatore PolyBLEP anti-aliased + filtro risonante Zero-Delay Feedback.',
        innerBlocks: [
          { id: 'b0', label: 'Inviluppo ADSR & VCA', faustCode: 'ADSR Envelope', colour: '#D67248', params: [{ key: 'vol', label: 'Volume', valueText: '1.00', norm: 0.67, isExposed: true }, { key: 'decay', label: 'Decay', valueText: '0.65 s', norm: 0.25, isExposed: true }] },
          { id: 'b1', label: 'Oscillatore & Filtro ZDF', faustCode: 'PolyBLEP + ZDF Filter', colour: '#E08A54', params: [{ key: 'cutoff', label: 'Cutoff', valueText: '3200 Hz', norm: 0.52, isExposed: true }, { key: 'res', label: 'Risonanza', valueText: '1.4', norm: 0.20, isExposed: true }] }
        ],
        elements: hubKnobs(vaParams, 295, 36, 18, 66, '#D67248'),
        rimJacks: stdInstJacks(295, 195, vaParams, 36, 18)
      }),

      comp({
        id: 'ins-theremin-3d', category: 'STRUMENTI', subfolder: 'Sintesi Fisica & Drum DSP', showVu: true,
        name: 'Spatial Theremin 3D', subtitle: 'Sintetizzatore Espressivo (Faust)', hint: 'Theremin continuo con scala modale e portamento Glide',
        colorHex: '#E08A54', width: 295, height: 195,
        moduleFunctionNote: 'Ideale con Modulo Mani X/Y/Z o Theremin Microfono/CV con portamento continuo.',
        innerBlocks: [
          { id: 'b0', label: 'Antenna Volume', faustCode: 'Smooth Gain Stage', colour: '#E08A54', params: [{ key: 'vol', label: 'Volume', valueText: '1.00', norm: 0.67, isExposed: true }] },
          { id: 'b1', label: 'Antenna Pitch & Portamento', faustCode: 'Scale Quantizer + Glide', colour: '#D67248', params: [{ key: 'scale', label: 'Scala', valueText: 'Minore', norm: 0.20, isExposed: true }, { key: 'decay', label: 'Glide', valueText: '0.045 s', norm: 0.18, isExposed: true }] }
        ],
        elements: hubKnobs(thereminParams, 295, 36, 18, 66, '#E08A54'),
        rimJacks: stdInstJacks(295, 195, thereminParams, 36, 18)
      }),

      comp({
        id: 'ins-karplus-pluck', category: 'STRUMENTI', subfolder: 'Sintesi Fisica & Drum DSP', showVu: true,
        name: 'Kalimba & Acoustic Pluck', subtitle: 'Karplus-Strong (Faust)', hint: 'Pizzicato fisico a guida d\'onda per arpa, kalimba e corde',
        colorHex: '#D97B4A', width: 295, height: 195,
        moduleFunctionNote: 'Eccita una linea di ritardo accordata con impulso breve per pizzicati realistici.',
        innerBlocks: [
          { id: 'b0', label: 'Stadio Uscita', faustCode: 'VCA Output', colour: '#D97B4A', params: [{ key: 'vol', label: 'Volume', valueText: '1.00', norm: 0.67, isExposed: true }] },
          { id: 'b1', label: 'Guida d\'Onda & Corda', faustCode: 'Karplus Waveguide', colour: '#C95A42', params: [{ key: 'decay', label: 'Damping', valueText: '1.50 s', norm: 0.36, isExposed: true }, { key: 'cutoff', label: 'Brilliance', valueText: '4500 Hz', norm: 0.60, isExposed: true }] }
        ],
        elements: hubKnobs(karplusParams, 295, 36, 18, 66, '#D97B4A'),
        rimJacks: stdInstJacks(295, 195, karplusParams, 36, 18)
      }),

      comp({
        id: 'ins-drum-analog', category: 'STRUMENTI', subfolder: 'Sintesi Fisica & Drum DSP', showVu: true,
        name: 'Kit Percussioni Analogico', subtitle: '5 Voci discrete con trigger dedicati', hint: '5 Voci Discrete (Kick, Snare, Hat, Clap, Tom) + Voci Singole',
        colorHex: '#B8433E', width: 340, height: 205,
        moduleFunctionNote: 'Full Drum Kit 5-voci con trigger dedicati per Kick, Snare, Hi-Hat, Clap e Tom.',
        innerBlocks: [
          { id: 'b0', label: 'Stadio Uscita & Drive', faustCode: 'Master Gain + Saturation', colour: '#B8433E', params: [{ key: 'vol', label: 'Volume', valueText: '1.00', norm: 0.67, isExposed: true }, { key: 'drive', label: 'Drive', valueText: '20 %', norm: 0.20, isExposed: false }] },
          { id: 'b1', label: 'Sintesi Percussiva 5-Voci', faustCode: '808 / Acoustic Pitch & Decay', colour: '#C95A42', params: [{ key: 'pitch', label: 'Pitch', valueText: '0.0 st', norm: 0.50, isExposed: true }, { key: 'decay', label: 'Decay', valueText: '1.0 x', norm: 0.33, isExposed: true }] }
        ],
        elements: hubKnobs(drumKitParams, 340, 60, 18, 72, '#B8433E'),
        rimJacks: [
          jack('in', 'inst', 'inst:in (Da Modulo)', 18, 'Hardware link', null, { side: 'left', y: 18, colorHex: '#FF7575' }),
          ...['kick', 'snare', 'hat', 'clap', 'tom'].map((d, di) =>
            jack('in', 'trig', `trigger:${d}`, 42 + di * 24, `Trigger ${d}`, null, { side: 'left', y: 42 + di * 24, edgeTag: d.toUpperCase().slice(0, 3), colorHex: '#FF7A18' })
          ),
          jack('in', 'midi', 'midi:in (MIDI GM)', 166, 'Mappa MIDI Drum GM', null, { side: 'left', y: 166, colorHex: '#CCA8F9' }),
          jack('out', 'audio', 'audio:out (OUT)', 24, 'Uscita stereo Drum Kit', null, { side: 'right', x: 340, y: 24, colorHex: '#FCFAF2' }),
          ...knobParamPins(drumKitParams, 340, 205, 60, 18, 'direct')
        ]
      }),

      ...drumVoices,

      comp({
        id: 'ins-daisy-drum', category: 'STRUMENTI', subfolder: 'Sintesi Fisica & Drum DSP', showVu: true,
        name: 'Daisy DSP Percussion', subtitle: 'Plaits Modeling Drum (DaisySP)', hint: 'Synth percussivo fisico stile Mutable Plaits (Kick/Snare/HiHat)',
        colorHex: '#C2514B', width: 330, height: 200,
        moduleFunctionNote: 'Sintesi percussiva DaisySP a modellazione modale e analogica 5-voci.',
        elements: hubKnobs(daisyDrumParams, 330, 60, 18, 72, '#C2514B'),
        rimJacks: [
          jack('in', 'inst', 'inst:in (Da Modulo)', 18, 'Hardware link', null, { side: 'left', y: 18, colorHex: '#FF7575' }),
          ...['kick', 'snare', 'hat', 'clap', 'tom'].map((d, di) =>
            jack('in', 'trig', `trigger:${d}`, 42 + di * 24, `Trigger ${d}`, null, { side: 'left', y: 42 + di * 24, edgeTag: d.toUpperCase().slice(0, 3), colorHex: '#FF7A18' })
          ),
          jack('in', 'midi', 'midi:in (MIDI GM)', 166, 'MIDI GM', null, { side: 'left', y: 166, colorHex: '#CCA8F9' }),
          jack('out', 'audio', 'audio:out (OUT)', 24, 'Uscita stereo', null, { side: 'right', x: 330, y: 24, colorHex: '#FCFAF2' }),
          ...knobParamPins(daisyDrumParams, 330, 200, 60, 18, 'direct')
        ]
      }),

      comp({
        id: 'ext-vst3-inst', category: 'STRUMENTI', subfolder: 'Plugin Esterni (VST3)', showVu: true,
        name: 'VST3 Instrument Bridge', subtitle: 'Plugin Bridge VST3 (vuoto)', hint: 'Carica synth/sampler .vst3 esterni con 4 Macro CV & GUI',
        colorHex: '#4C72B0', width: 416, height: 226,
        moduleFunctionNote: 'Ospita qualsiasi Virtual Instrument .vst3 locale con finestra editor nativa e 4 Macro CV assegnabili.',
        elements: [
          el('hub_combo', 14, 56, 388, 22, 'VST3 Synth Bridge — Scegli .vst3 / Apri GUI', 'Sceglie plugin VST3 e apre GUI nativa', { fillColor: '#F3ECDC' }),
          ...hubKnobs(midiKbdSynthParams, 416, 42, 18, 88, '#4C72B0', { compact: true })
        ],
        rimJacks: stdInstJacks(416, 226, midiKbdSynthParams, 42, 18)
      }),

      // ==================== EFFETTI ====================
      ...allEffects,

      // ==================== BUDDY ====================
      comp({
        id: 'buddy-bpm', category: 'BUDDY', subfolder: 'Buddy Companion', showVu: false, hideTabBtn: true,
        name: 'Buddy Master BPM', subtitle: 'Master BPM & Clock Sync', hint: 'Controllo Tempo BPM 30..300 con Potenziometro, LCD & Sync',
        colorHex: '#F5CB58', width: 260, height: 160,
        moduleFunctionNote: 'Invia il tempo globale via SyncSquare sync:bpm + trigger clock ai sequencer.',
        elements: [
          el('lcd', 14, 38, 232, 22, '120.0 BPM', 'Display Tempo BPM'),
          ...hubKnobs([{ key: 'bpm', label: 'BPM', valueText: '120 BPM', norm: 0.33 }], 260, 36, 18, 66, '#F5CB58', { knobH: 84, uniformMd: true })
        ],
        rimJacks: [
          jack('out', 'sync', 'sync:bpm (BPM Bus)', 70, 'Sincronia BPM gialla', null, { side: 'right', x: 260, y: 70, edgeTag: 'BPM', colorHex: '#F5CB58' }),
          jack('out', 'trig', 'trigger:clock (Clock)', 118, 'Impulso beat continuo', null, { side: 'right', x: 260, y: 118, edgeTag: 'CLK', colorHex: '#FF7A18' }),
          jack('in',  'cv',   'param:direct.bpm (BPM)', 139, 'CV su BPM', null, { side: 'bottom', x: 139, y: 160, colorHex: '#A09B91' })
        ]
      }),

      comp({
        id: 'buddy-steps', category: 'BUDDY', subfolder: 'Buddy Companion', showVu: false, hideTabBtn: true,
        name: 'Buddy Master Steps', subtitle: 'Master Steps Controller', hint: 'Controllo numero Step (1..64) con SyncSquare lilla',
        colorHex: '#CCA8F9', width: 260, height: 160,
        moduleFunctionNote: 'Imposta la lunghezza passi per tutti i sequencer collegati via sync:steps.',
        elements: [
          el('lcd', 14, 38, 232, 22, '16 STEPS', 'Display numero passi'),
          el('hub_buddy_widget', 36, 68, 188, 76, '16 PASSI', 'Clicca + / - o ruota manopola per 1..64 step', { fillColor: '#F3ECDC' })
        ],
        rimJacks: [
          jack('out', 'sync', 'sync:steps (Steps Bus)', 70, 'Sync numero passi Lilla', null, { side: 'right', x: 260, y: 70, edgeTag: 'STP', colorHex: '#CCA8F9' })
        ]
      }),

      comp({
        id: 'buddy-chord', category: 'BUDDY', subfolder: 'Buddy Companion', showVu: false, hideTabBtn: true,
        name: 'Buddy Accordo', subtitle: 'Master Chord & Key Sync', hint: 'Selettore Tonica e Tipo Accordo con Pin Sync Verde',
        colorHex: '#34A853', width: 260, height: 160,
        moduleFunctionNote: 'Trasmette l\'accordo corrente (es. C min7) a Quantizer, Arpeggiatore, Step Sequencer e Piano Roll.',
        elements: [
          el('knob_md', 12, 44, 78, 102, 'NOTA', 'Seleziona tonica C..B', { valueText: 'C', norm: 0.0, accentColor: '#34A853' }),
          el('hub_buddy_widget', 96, 46, 146, 98, 'Cm7  [Triade/7a]', 'Clicca per tipo accordo', { fillColor: '#F3ECDC' })
        ],
        rimJacks: [
          jack('out', 'sync', 'sync:chord (Chord Sync)', 70, 'Sync Accordo Verde', null, { side: 'right', x: 260, y: 70, edgeTag: 'CRD', colorHex: '#34A853' }),
          jack('in',  'cv',   'param:direct.root (NOTA)', 51, 'CV su Tonica', null, { side: 'bottom', x: 51, y: 160, colorHex: '#A09B91' })
        ]
      }),

      comp({
        id: 'buddy-math', category: 'BUDDY', subfolder: 'Buddy Math & CV', showVu: false, hideTabBtn: true,
        name: 'Buddy Math (Blender Style)', subtitle: 'Math & CV Processor', hint: 'Operazioni Matematiche CV (+, -, *, /)',
        colorHex: '#68BBF8', width: 200, height: 193,
        moduleFunctionNote: 'Combina due segnali CV A e B (o A con costante regolabile dalla manopola).',
        elements: [
          el('knob_md', 62, 91, 78, 102, 'VAL B', 'Valore B manuale', { valueText: '1.00', norm: 1.0, accentColor: '#68BBF8' }),
          el('hub_buddy_widget', 28, 44, 145, 28, 'OP: ADD (A + B)', 'Selettore operazione a tendina: Addizione, Sottrazione, Moltiplicazione, Divisione', { fillColor: '#F3ECDC' })
        ],
        rimJacks: [
          jack('in',  'cv', 'mod:a (Ingresso A)',     60,  'Segnale CV A', null, { side: 'left', y: 60,  edgeTag: 'A',   colorHex: '#68BBF8' }),
          jack('in',  'cv', 'mod:b (Ingresso B)',     124, 'Segnale CV B', null, { side: 'left', y: 124, edgeTag: 'B',   colorHex: '#7DE493' }),
          jack('out', 'cv', 'mod:out (Risultato)',    88,  'Uscita CV risultante', null, { side: 'right', x: 200, y: 88, edgeTag: 'OUT', colorHex: '#68BBF8' }),
          jack('in',  'cv', 'param:direct.b (VAL B)', 101, 'CV su Val B', null, { side: 'bottom', x: 101, y: 193, colorHex: '#A09B91' })
        ]
      }),

      comp({
        id: 'buddy-invert', category: 'BUDDY', subfolder: 'Buddy Math & CV', showVu: false, hideTabBtn: true,
        name: 'Buddy Inverti Polarita', subtitle: 'Invertitore Rapido Polarita', hint: 'Inverte segnale CV (1 - x unipolare o -x bipolare)',
        colorHex: '#FF9F64', width: 240, height: 150,
        moduleFunctionNote: 'Inverte qualsiasi modulazione LFO, Vision o Envelope con 1 click.',
        elements: [
          el('hub_buddy_widget', 16, 48, 208, 84, 'INVERT: 1 - x (Unipolare)', 'Clicca per commutare 1-x / -x', { fillColor: '#F3ECDC' })
        ],
        rimJacks: [
          jack('in',  'cv', 'mod:in (CV In)',   70, 'Segnale CV da invertire', null, { side: 'left',  y: 70, edgeTag: 'IN',  colorHex: '#FF9F64' }),
          jack('out', 'cv', 'mod:out (CV Out)', 70, 'Segnale CV invertito',    null, { side: 'right', x: 240, y: 70, edgeTag: 'INV', colorHex: '#FF9F64' })
        ]
      }),

      buddyGrids,
      buddyMarbles,
      buddyStochas,
      buddyParsimonious,

      comp({
        id: 'util-circle-sequencer', category: 'BUDDY', subfolder: 'Sequencer & Ritmo', showVu: false,
        name: 'Sequencer Circolare Radiale', subtitle: '4 Anelli Poliritmici', hint: '4 Anelli Poliritmici Concentrici con Lancetta & Trigger Out',
        colorHex: '#B57845', width: 320, height: 285,
        moduleFunctionNote: '4 anelli euclidei/poliritmici concentrici con uscita trigger indipendente per anello.',
        elements: [
          el('hub_circle_seq', 38, 46, 244, 224, 'Anelli Poliritmici 1..4', 'Click sugli step per attivare/disattivare impulsi')
        ],
        rimJacks: [
          jack('in',  'trig', 'trigger:in (Trig)',   28,  'Clock/Step', null, { side: 'left', y: 28, colorHex: '#FF7A18' }),
          jack('in',  'sync', 'sync:bpm (BPM)',      56,  'BPM Sync',   null, { side: 'left', y: 56, colorHex: '#F5CB58' }),
          jack('in',  'sync', 'sync:steps (Steps)',  84,  'Steps Sync', null, { side: 'left', y: 84, colorHex: '#CCA8F9' }),
          jack('out', 'trig', 'trigger:ring1 (R1)',  81,  'Trigger Anello 1', null, { side: 'right', x: 320, y: 81,  edgeTag: 'R1', colorHex: '#FF7A18' }),
          jack('out', 'trig', 'trigger:ring2 (R2)',  129, 'Trigger Anello 2', null, { side: 'right', x: 320, y: 129, edgeTag: 'R2', colorHex: '#FF7A18' }),
          jack('out', 'trig', 'trigger:ring3 (R3)',  177, 'Trigger Anello 3', null, { side: 'right', x: 320, y: 177, edgeTag: 'R3', colorHex: '#FF7A18' }),
          jack('out', 'trig', 'trigger:ring4 (R4)',  225, 'Trigger Anello 4', null, { side: 'right', x: 320, y: 225, edgeTag: 'R4', colorHex: '#FF7A18' })
        ]
      }),

      comp({
        id: 'util-drum-grid-sequencer', category: 'BUDDY', subfolder: 'Sequencer & Ritmo', showVu: false,
        name: 'Drum Sequencer a Griglia', subtitle: '16 Step Drum Machine', hint: '16 Step Drum Machine a 4 tracce (Kick, Snare, Clap, Hat)',
        colorHex: '#B57845', width: 340, height: 185,
        moduleFunctionNote: 'Griglia 16×4 classica con trigger discreti per le 4 tracce.',
        elements: [
          el('hub_drum_grid', 12, 46, 304, 126, 'Griglia 16x4', '4 tracce percussive indipendenti')
        ],
        rimJacks: [
          jack('in',  'trig', 'trigger:in (Trig)',   28,  'Clock/Reset', null, { side: 'left', y: 28, colorHex: '#FF7A18' }),
          jack('in',  'sync', 'sync:bpm (BPM)',      56,  'BPM Sync',    null, { side: 'left', y: 56, colorHex: '#F5CB58' }),
          jack('in',  'sync', 'sync:steps (Steps)',  84,  'Steps Sync',  null, { side: 'left', y: 84, colorHex: '#CCA8F9' }),
          jack('out', 'trig', 'trigger:kick',        60,  'Trigger Kick',  null, { side: 'right', x: 340, y: 60,  edgeTag: 'BD',  colorHex: '#FF7A18' }),
          jack('out', 'trig', 'trigger:snare',       89,  'Trigger Snare', null, { side: 'right', x: 340, y: 89,  edgeTag: 'SD',  colorHex: '#FF7A18' }),
          jack('out', 'trig', 'trigger:clap',        118, 'Trigger Clap',  null, { side: 'right', x: 340, y: 118, edgeTag: 'CP',  colorHex: '#FF7A18' }),
          jack('out', 'trig', 'trigger:hat',         147, 'Trigger Hat',   null, { side: 'right', x: 340, y: 147, edgeTag: 'HH',  colorHex: '#FF7A18' })
        ]
      }),

      comp({
        id: 'util-step-sequencer', category: 'BUDDY', subfolder: 'Sequencer & Ritmo', showVu: false,
        name: 'Step Sequencer 8/16', subtitle: 'Sequencer Melodico & Ritmico', hint: 'Sequencer a barre step con BPM, Passi, Swing, Gate',
        colorHex: '#BF844E', width: 330, height: 215,
        moduleFunctionNote: 'Barre verticali regolabili per melodia + 4 parametri esposti in basso.',
        elements: [
          el('hub_step_bars', 18, 44, 294, 70, '8 Step Melodici', 'Altezza barre step'),
          ...hubKnobs(stepSeqParams, 330, 36, 18, 120, '#BF844E')
        ],
        rimJacks: [
          jack('in',  'trig', 'trigger:in (Trig)',   28,  'Clock/Step', null, { side: 'left', y: 28,  colorHex: '#FF7A18' }),
          jack('in',  'sync', 'sync:bpm (BPM)',      56,  'BPM Sync',   null, { side: 'left', y: 56,  colorHex: '#F5CB58' }),
          jack('in',  'sync', 'sync:steps (Steps)',  84,  'Steps Sync', null, { side: 'left', y: 84,  colorHex: '#CCA8F9' }),
          jack('in',  'sync', 'sync:chord (Chord)',  112, 'Chord Sync', null, { side: 'left', y: 112, colorHex: '#34A853' }),
          jack('out', 'midi', 'midi:out (MIDI)',     28,  'Note MIDI',  null, { side: 'right', x: 330, y: 28, colorHex: '#CCA8F9' }),
          jack('out', 'trig', 'trigger:out (TRIG)',  58,  'Gate Trigger',null,{ side: 'right', x: 330, y: 58, colorHex: '#FF7A18' }),
          jack('out', 'cv',   'cv:pitch (Pitch CV)', 88,  'Pitch CV',   null, { side: 'right', x: 330, y: 88, colorHex: '#BF844E' }),
          ...knobParamPins(stepSeqParams, 330, 215, 36, 18, 'direct')
        ]
      }),

      comp({
        id: 'util-piano-roll', category: 'BUDDY', subfolder: 'Sequencer & Ritmo', showVu: false,
        name: 'Piano Roll Libero', subtitle: 'Piano Roll Melodico', hint: 'Griglia melodica a 16 step con MIDI, Trigger, Pitch CV & Gate',
        colorHex: '#C68F5A', width: 340, height: 210,
        moduleFunctionNote: 'Sequencer Piano Roll con celle polifoniche e uscite MIDI + CV/Gate.',
        elements: [
          el('hub_piano_roll', 12, 46, 304, 150, 'Piano Roll 16x12', 'Griglia note polifoniche')
        ],
        rimJacks: [
          jack('in',  'trig', 'trigger:in (Trig)',   28,  'Clock/Step', null, { side: 'left', y: 28,  colorHex: '#FF7A18' }),
          jack('in',  'sync', 'sync:bpm (BPM)',      56,  'BPM Sync',   null, { side: 'left', y: 56,  colorHex: '#F5CB58' }),
          jack('in',  'sync', 'sync:steps (Steps)',  84,  'Steps Sync', null, { side: 'left', y: 84,  colorHex: '#CCA8F9' }),
          jack('in',  'sync', 'sync:chord (Chord)',  112, 'Chord Sync', null, { side: 'left', y: 112, colorHex: '#34A853' }),
          jack('out', 'midi', 'midi:out (MIDI)',     34,  'Note MIDI',  null, { side: 'right', x: 340, y: 34,  colorHex: '#CCA8F9' }),
          jack('out', 'trig', 'trigger:out (TRIG)',  68,  'Trigger',    null, { side: 'right', x: 340, y: 68,  colorHex: '#FF7A18' }),
          jack('out', 'cv',   'cv:pitch (Pitch CV)', 102, 'CV Pitch',   null, { side: 'right', x: 340, y: 102, colorHex: '#68BBF8' }),
          jack('out', 'cv',   'mod:gate (Gate)',     136, 'Gate',       null, { side: 'right', x: 340, y: 136, colorHex: '#7DE493' })
        ]
      }),

      comp({
        id: 'util-arpeggiator', category: 'BUDDY', subfolder: 'Sequencer & Ritmo', showVu: false,
        name: 'Arpeggiatore Espressivo', subtitle: 'Up, Down, Up/Down, Random', hint: 'Arpeggia accordi MIDI in ingresso con sincronia BPM/Steps/Chord',
        colorHex: '#CF9B66', width: 295, height: 195,
        moduleFunctionNote: 'Arpeggiatore sincronizzabile al clock e all\'accordo globale.',
        elements: hubKnobs(arpParams, 295, 36, 18, 66, '#CF9B66'),
        rimJacks: [
          jack('in',  'midi', 'midi:in (Accordi)',   28,  'Accordi MIDI', null, { side: 'left', y: 28,  colorHex: '#CCA8F9' }),
          jack('in',  'trig', 'trigger:in (Trig)',   56,  'Step trigger', null, { side: 'left', y: 56,  colorHex: '#FF7A18' }),
          jack('in',  'sync', 'sync:bpm (BPM)',      84,  'BPM Sync',     null, { side: 'left', y: 84,  colorHex: '#F5CB58' }),
          jack('in',  'sync', 'sync:steps (Steps)',  112, 'Steps Sync',   null, { side: 'left', y: 112, colorHex: '#CCA8F9' }),
          jack('in',  'sync', 'sync:chord (Chord)',  140, 'Chord Sync',   null, { side: 'left', y: 140, colorHex: '#34A853' }),
          jack('out', 'midi', 'midi:out (MIDI)',     28,  'Note arpeggiate', null, { side: 'right', x: 295, y: 28, colorHex: '#CCA8F9' }),
          jack('out', 'trig', 'trigger:out (TRIG)',  58,  'Impulso nota', null, { side: 'right', x: 295, y: 58, colorHex: '#FF7A18' }),
          jack('out', 'cv',   'mod:out (Pitch CV)',  88,  'CV Melodia',   null, { side: 'right', x: 295, y: 88, colorHex: '#CF9B66' }),
          ...knobParamPins(arpParams, 295, 195, 36, 18, 'direct')
        ]
      }),

      comp({
        id: 'util-chord-generator', category: 'BUDDY', subfolder: 'Armonia & Accordi', showVu: true,
        name: 'Chord Machine & Harmonizer', subtitle: 'Armonizzatore 4 Voci (DSP)', hint: 'Genera accordi a 4 voci da singole note o trigger',
        colorHex: '#C88B4B', width: 295, height: 195,
        moduleFunctionNote: 'Converte una tonica in accordo a 4 voci con synth interno e uscita MIDI.',
        elements: hubKnobs(chordGenParams, 295, 36, 18, 66, '#C88B4B'),
        rimJacks: [
          jack('in',  'midi', 'midi:in (Root MIDI)', 28,  'Nota MIDI radice', null, { side: 'left', y: 28,  colorHex: '#CCA8F9' }),
          jack('in',  'trig', 'trigger:in (Trig)',   56,  'Trigger accordo',  null, { side: 'left', y: 56,  colorHex: '#FF7A18' }),
          jack('in',  'sync', 'sync:bpm (BPM)',      84,  'BPM Sync',         null, { side: 'left', y: 84,  colorHex: '#F5CB58' }),
          jack('in',  'sync', 'sync:steps (Steps)',  112, 'Steps Sync',       null, { side: 'left', y: 112, colorHex: '#CCA8F9' }),
          jack('in',  'sync', 'sync:chord (Chord)',  140, 'Chord Sync',       null, { side: 'left', y: 140, colorHex: '#34A853' }),
          jack('out', 'audio','audio:out (Audio)',   24,  'Sintesi pad interno', null, { side: 'right', x: 295, y: 24, colorHex: '#FCFAF2' }),
          jack('out', 'midi', 'midi:out (Harmony)',  54,  'Accordo MIDI',     null, { side: 'right', x: 295, y: 54, colorHex: '#CCA8F9' }),
          jack('out', 'cv',   'mod:out (Chord CV)',  84,  'CV intonazione',   null, { side: 'right', x: 295, y: 84, colorHex: '#CCA8F9' }),
          ...knobParamPins(chordGenParams, 295, 195, 36, 18, 'direct')
        ]
      }),

      comp({
        id: 'ut-scale-lock', category: 'BUDDY', subfolder: 'Armonia & Accordi', showVu: false,
        name: 'Smart Scale Quantizer', subtitle: 'Quantizzatore Scale (Bespoke)', hint: 'Blocca note MIDI e CV nella scala o accordo scelto',
        colorHex: '#D29B5C', width: 295, height: 195,
        moduleFunctionNote: 'Quantizza qualsiasi CV continuo o nota MIDI alla scala desiderata.',
        elements: hubKnobs(scaleParams, 295, 36, 18, 66, '#D29B5C', { uniformMd: true }),
        rimJacks: [
          jack('in',  'cv',   'mod:in (Raw CV)',   32, 'CV libero',   null, { side: 'left', y: 32, colorHex: '#60D892' }),
          jack('in',  'midi', 'midi:in (MIDI In)', 62, 'MIDI libero', null, { side: 'left', y: 62, colorHex: '#CCA8F9' }),
          jack('in',  'sync', 'sync:chord (Chord)',92, 'Chord Sync',  null, { side: 'left', y: 92, colorHex: '#34A853' }),
          jack('out', 'cv',   'mod:out (Quant CV)',32, 'CV in scala', null, { side: 'right', x: 295, y: 32, colorHex: '#60D892' }),
          jack('out', 'midi', 'midi:out (Quant MIDI)',62,'MIDI in scala',null,{ side: 'right', x: 295, y: 62, colorHex: '#CCA8F9' }),
          ...knobParamPins(scaleParams, 295, 195, 36, 18, 'direct')
        ]
      }),

      buddyHarmBrain,
      buddyClockedMaster,

      comp({
        id: 'mod-env-follower', category: 'BUDDY', subfolder: 'Modulatori CV', showVu: true,
        name: 'Dynamic Envelope Follower', subtitle: 'Estrattore Inviluppo Audio-to-CV', hint: 'Converte la dinamica di qualsiasi audio in CV modulare',
        colorHex: '#AD7A56', width: 295, height: 195,
        moduleFunctionNote: 'Estrae picchi/RMS audio per modulare filtri, volume o parametri synth.',
        elements: hubKnobs(envFollowerParams, 295, 36, 18, 66, '#AD7A56', { uniformMd: true }),
        rimJacks: [
          jack('in',  'audio', 'audio:in (Audio Sidechain)', 28, 'Segnale audio', null, { side: 'left', y: 28, colorHex: '#FCFAF2' }),
          jack('out', 'cv',    'mod:out (Envelope CV)',      36, 'CV Dinamico',   null, { side: 'right', x: 295, y: 36, colorHex: '#F5CB58' }),
          ...knobParamPins(envFollowerParams, 295, 195, 36, 18, 'direct')
        ]
      }),

      comp({
        id: 'mod-lfo-poly', category: 'BUDDY', subfolder: 'Modulatori CV', showVu: false, hideTabBtn: true,
        name: 'LFO Multi-Onda', subtitle: 'Modulazione (Faust)', hint: 'Oscillatore LFO Sin/Tri/Saw/S&H su sfondo marrone scuro',
        colorHex: '#7B573C', width: 295, height: 168,
        moduleFunctionNote: 'LFO compatto su sfondo marrone (#7B573C) con 3 manopole a Y=56 e uscite CV + Trigger ciclo.',
        elements: hubKnobs(lfoParams, 295, 16, 16, 56, '#E9B949', { uniformMd: true, darkMode: true, knobH: 84 }),
        rimJacks: [
          jack('in',  'sync', 'sync:bpm (BPM Sync)', 28, 'Sync rate', null, { side: 'left', y: 28, colorHex: '#F5CB58' }),
          jack('out', 'cv',   'mod:out (LFO CV)',    38, 'Onda LFO continua', null, { side: 'right', x: 295, y: 38, colorHex: '#FF9840' }),
          jack('out', 'trig', 'trigger:out (Cycle)', 72, 'Trigger ogni ciclo', null, { side: 'right', x: 295, y: 72, colorHex: '#FF7A18' }),
          ...knobParamPins(lfoParams, 295, 168, 16, 16, 'direct')
        ]
      }),

      buddyPhraseDirector,
      songMixer,
      modTrackNode,

      comp({
        id: 'ut-looper-tape', category: 'BUDDY', subfolder: 'Looper & Performance', showVu: true,
        name: 'Analog Tape Looper', subtitle: 'Registratore Magnetico a Bobine', hint: 'Loop Audio real-time a bobine rotanti con Overdub & BPM Sync',
        colorHex: '#9E6640', width: 325, height: 238,
        moduleFunctionNote: 'Tape Looper con bobine superiori (y=44..142) e manopole Volume/Overdub/Mix in basso (y=148).',
        elements: [
          el('hub_tape_deck', 24, 44, 277, 98, 'Bobine Tape REC / PLAY', 'Animazione bobine magnetiche'),
          ...hubKnobs(looperParams, 325, 36, 18, 148, '#9E6640')
        ],
        rimJacks: [
          jack('in',  'audio', 'audio:in (Audio In)',   28, 'Audio da registrare', null, { side: 'left', y: 28, colorHex: '#FCFAF2' }),
          jack('in',  'trig',  'trigger:in (Rec/Play)', 58, 'Pedale Rec/Play',     null, { side: 'left', y: 58, colorHex: '#FF7A18' }),
          jack('in',  'sync',  'sync:bpm (BPM)',        88, 'Sync loop BPM',       null, { side: 'left', y: 88, colorHex: '#F5CB58' }),
          jack('out', 'audio', 'audio:out (Tape OUT)',  28, 'Audio loop misto',    null, { side: 'right', x: 325, y: 28, colorHex: '#FCFAF2' }),
          ...knobParamPins(looperParams, 325, 238, 36, 18, 'direct')
        ]
      }),

      comp({
        id: 'ext-lua-script', category: 'BUDDY', subfolder: 'Scripting Lua (MIT)', showVu: true,
        name: 'Lua 5.4 Sandbox Node', subtitle: 'Lua 5.4 Sandbox', hint: 'Esegui script custom Lua real-time MIDI / Trigger / CV / 4 Parametri',
        colorHex: '#4E7C74', width: 416, height: 236,
        moduleFunctionNote: 'Nodo programmabile Lua 5.4 con strip selettore, Play/Stop, Editor [CODE], Ricarica e 5 manopole esposte (y=84).',
        elements: [
          el('hub_lua_strip', 42, 42, 358, 28, 'Lua: arp_euclidean.lua', 'Carica, avvia o modifica script Lua'),
          ...hubKnobs(luaParams, 416, 42, 18, 84, '#4E7C74', { compact: true })
        ],
        rimJacks: [
          jack('in',  'midi', 'midi:in (MIDI In)',   32,  'MIDI in Lua',        null, { side: 'left', y: 32,  colorHex: '#CCA8F9' }),
          jack('in',  'trig', 'trigger:in (Trig)',   62,  'Trigger step Lua',   null, { side: 'left', y: 62,  colorHex: '#FF7A18' }),
          jack('in',  'trig', 'trigger:reset (RST)', 92,  'Reset script Lua',   null, { side: 'left', y: 92,  colorHex: '#FF7A18' }),
          jack('in',  'sync', 'sync:bpm (BPM)',      122, 'Clock BPM Lua',      null, { side: 'left', y: 122, colorHex: '#F5CB58' }),
          jack('out', 'midi', 'midi:out (MIDI Out)', 32,  'MIDI elaborato Lua', null, { side: 'right', x: 416, y: 32,  colorHex: '#CCA8F9' }),
          jack('out', 'trig', 'trigger:out (Trig)',  62,  'Trigger out Lua',    null, { side: 'right', x: 416, y: 62,  colorHex: '#FF7A18' }),
          jack('out', 'trig', 'trigger:accent (Acc)',92,  'Accent out Lua',     null, { side: 'right', x: 416, y: 92,  colorHex: '#FF7A18' }),
          jack('out', 'cv',   'mod:out (CV Out)',    122, 'Uscita CV Lua',      null, { side: 'right', x: 416, y: 122, colorHex: '#44A86B' }),
          ...knobParamPins(luaParams, 416, 236, 42, 18, 'direct')
        ]
      })
    ];
  }

  // ---------------------------------------------------------------------------
  // Stato Libreria & Persistenza
  // ---------------------------------------------------------------------------
  let library = null;
  let currentId = null;
  const collapsed = new Set();
  let drumVoicesOpen = false;
  let dirty = false;
  let baselineSnapshot = null;

  function captureBaseline() {
    if (library) {
      baselineSnapshot = JSON.parse(JSON.stringify(library));
    }
  }

  function computeDiff() {
    if (!baselineSnapshot || !library) return { modified: [], added: [], removed: [] };
    const baseMap = new Map(baselineSnapshot.map(c => [c.id, c]));
    const curMap = new Map(library.map(c => [c.id, c]));

    const added = [];
    const modified = [];
    const removed = [];

    for (const cur of library) {
      if (!baseMap.has(cur.id)) {
        added.push(cur);
      } else {
        const base = baseMap.get(cur.id);
        const curJson = JSON.stringify(cur);
        const baseJson = JSON.stringify(base);
        if (curJson !== baseJson) {
          const changedFields = {};
          const allKeys = new Set([...Object.keys(cur), ...Object.keys(base)]);
          for (const k of allKeys) {
            if (JSON.stringify(cur[k]) !== JSON.stringify(base[k])) {
              changedFields[k] = { before: base[k], after: cur[k] };
            }
          }
          modified.push({
            id: cur.id,
            name: cur.name,
            category: cur.category,
            subfolder: cur.subfolder,
            changed_fields: changedFields,
            updated_component: cur
          });
        }
      }
    }

    for (const base of baselineSnapshot) {
      if (!curMap.has(base.id)) {
        removed.push({ id: base.id, name: base.name, category: base.category });
      }
    }

    return { added, modified, removed };
  }

  function loadLibrary() {
    try {
      const raw = localStorage.getItem(LS_KEY);
      if (raw) library = JSON.parse(raw);
    } catch (e) { library = null; }
    if (!Array.isArray(library) || library.length === 0) {
      library = defaultLibrary();
    }
    captureBaseline();
  }

  function persistLocal() {
    try { localStorage.setItem(LS_KEY, JSON.stringify(library)); } catch (e) {}
  }

  function markDirty() {
    dirty = true;
    const b = document.getElementById('libSaveBtn');
    if (b) b.style.background = '#E76F6F';
  }
  window.markLibDirty = markDirty;

  function commitCurrent() {
    if (!currentId || !library) return;
    const c = library.find(x => x.id === currentId);
    if (!c) return;
    c.name = cardState.name;
    c.subtitle = cardState.subtitle;
    c.category = cardState.category;
    c.subfolder = document.getElementById('cfgSubfolder').value;
    c.colorHex = cardState.colorHex;
    c.colorName = cardState.colorName;
    c.faceplateWidth = cardState.faceplateWidth || 295;
    c.faceplateHeight = cardState.faceplateHeight || 195;
    c.moduleFunctionNote = cardState.moduleFunctionNote || '';
    c.innerBlocks = JSON.parse(JSON.stringify(cardState.innerBlocks || []));
    c.elements = JSON.parse(JSON.stringify(cardState.elements || []));
    c.rimJacks = JSON.parse(JSON.stringify(cardState.rimJacks || []));
  }

  // Applica lo stile 1:1 dell'HUB alla card centrale (dimensioni esatte W × H senza offset)
  function applyHubCardVisuals(c) {
    const card = document.getElementById('mimoFreeCard');
    const face = document.getElementById('faceplateArea');
    const badge = document.getElementById('cardPortBadge');
    const topPlug = document.getElementById('topPhysPlug');
    const midiPill = document.getElementById('hdrMidiPill');
    const trigPill = document.getElementById('hdrTrigModePill');
    const cfgBtn = document.getElementById('hdrCfgBtn');
    const qrBtn = document.getElementById('hdrQrBtn');
    const vidBtn = document.getElementById('hdrVidBtn');
    const tabBtn = document.getElementById('hdrTabBtn');
    const pwrBtn = document.getElementById('hdrPwrBtn');
    const vuBar  = document.getElementById('vuBottomBar');

    const w = c.faceplateWidth || 295;
    const h = c.faceplateHeight || 195;
    card.style.width = `${w}px`;
    card.style.height = `${h}px`;
    card.style.minHeight = `${h}px`;
    face.style.height = `${h}px`;

    const isLfo = c.id === 'mod-lfo-poly';
    const isMidiKbd = c.id && c.id.startsWith('hw-midi-keyboard');
    const isVision = !!(c.isVision || c.id === 'hw-eye' || (c.id && (c.id.startsWith('hw-brows') || c.id.startsWith('hw-eyes') || c.id.startsWith('hw-smile') || c.id.startsWith('hw-mustache') || c.id.startsWith('hw-body') || c.id.startsWith('hw-gest-'))));
    const isSeqTrig = c.id && (c.id.includes('sequencer') || c.id.includes('piano-roll') || c.id.includes('drum-grid') || c.id.includes('circle-seq'));
    const hasVu = (c.showVu !== undefined)
      ? !!c.showVu
      : (c.nodeType === 'NestedEffect' || c.nodeType === 'InstrumentNode' || c.nodeType === 'MasterOut' || c.nodeType === 'SongMixer' || c.id === 'node-submaster' || c.id === 'track-node');

    if (isLfo) {
      card.style.borderColor = '#1F1A17';
      card.style.background = '#7B573C';
      document.getElementById('cardTitle').style.color = '#FCFAF2';
      document.getElementById('cardSubtitle').style.color = '#D6C7BA';
    } else if (isMidiKbd) {
      card.style.borderColor = '#6D4545';
      card.style.background = 'linear-gradient(0deg, #5F587AEE, #5F587AEE), #2A2C34';
      document.getElementById('cardTitle').style.color = '#FCFAF2';
      document.getElementById('cardSubtitle').style.color = '#C9CBD6';
    } else {
      card.style.borderColor = '#1F1A17';
      card.style.background = `linear-gradient(0deg, ${c.colorHex}52, ${c.colorHex}52), #F9F4E8`;
      document.getElementById('cardTitle').style.color = '#1F1A17';
      document.getElementById('cardSubtitle').style.color = '#524940';
    }

    if (badge) badge.style.display = 'none';
    if (topPlug) topPlug.style.display = 'none';
    if (midiPill) midiPill.style.display = isMidiKbd ? 'inline-block' : 'none';
    if (trigPill) trigPill.style.display = isSeqTrig ? 'inline-block' : 'none';
    if (cfgBtn) cfgBtn.style.display = (isVision || c.id === 'hw-drum' || c.id === 'hw-mic') ? 'inline-block' : 'none';
    if (qrBtn) qrBtn.style.display = 'none';
    if (vidBtn) vidBtn.style.display = isVision ? 'inline-block' : 'none';

    const hasSubCanvas = (c.nodeType === 'NestedEffect' || (c.nodeType === 'InstrumentNode' && !c.hideTabBtn)) && !isLfo;
    if (tabBtn) tabBtn.style.display = hasSubCanvas ? 'inline-block' : 'none';
    if (pwrBtn) pwrBtn.style.display = (c.nodeType === 'NestedEffect') ? 'inline-block' : 'none';
    if (vuBar) vuBar.style.display = hasVu ? 'block' : 'none';
  }

  function openComponent(id) {
    commitCurrent();
    const c = library.find(x => x.id === id);
    if (!c) return;
    currentId = id;

    cardState.id = c.id;
    cardState.name = c.name;
    cardState.subtitle = c.subtitle;
    cardState.category = c.category;
    cardState.subfolder = c.subfolder || '';
    cardState.nodeType = c.nodeType || 'InstrumentNode';
    cardState.portBadge = c.portBadge || '';
    cardState.colorHex = c.colorHex;
    cardState.colorName = c.colorName;
    cardState.faceplateWidth = c.faceplateWidth || 295;
    cardState.faceplateHeight = c.faceplateHeight || 195;
    cardState.moduleFunctionNote = c.moduleFunctionNote || '';
    cardState.innerBlocks = JSON.parse(JSON.stringify(c.innerBlocks || []));
    cardState.elements = JSON.parse(JSON.stringify(c.elements || []));
    cardState.rimJacks = JSON.parse(JSON.stringify(c.rimJacks || []));

    document.getElementById('cfgName').value = c.name;
    document.getElementById('cfgSubtitle').value = c.subtitle;
    document.getElementById('cfgCategory').value = c.category;
    document.getElementById('cfgSubfolder').value = c.subfolder || '';
    document.getElementById('cardTitle').innerText = c.name;
    document.getElementById('cardSubtitle').innerText = c.subtitle;

    const picker = document.getElementById('libColorPicker');
    if (picker) picker.value = toHex6(c.colorHex);

    applyHubCardVisuals(c);

    selectedElemIds.clear();
    selectedJackId = null;
    undoStack.length = 0;
    redoStack.length = 0;
    updateUndoRedoButtons();
    renderRimJacks();
    renderElements();
    updateInspector();
    updateSummary();
    renderTree();
    renderOptionalFeaturesPanel(c);
  }

  // ---------------------------------------------------------------------------
  // Funzioni Extra Opzionali per Plugin Complessi (Aggiungi / Togli)
  // ---------------------------------------------------------------------------
  function getOptionalFeaturesFor(c) {
    if (!c) return [];
    const feats = [];
    const col = c.colorHex || '#5FB7D4';

    if (c.id === 'hw-eye' || c.id === 'hw-body' || c.id === 'hw-gest-social') {
      feats.push(
        { key: 'feat_kinematic_lead', label: 'Kinematic Lead Prediction (0ms)', desc: 'Compensa 12-18ms di latenza videocamera stimando la velocita\'.',
          elements: [el('toggle', 14, 108, 128, 22, 'Kinematic Lead', 'ON/OFF', { fillColor: col, _featKey: 'feat_kinematic_lead' })],
          rimJacks: [], innerBlocks: [] },
        { key: 'feat_velocity_cv', label: 'Uscita CV Velocita\' & Energia', desc: 'Esporta la velocita\' istantanea di mani/corpo come segnale CV.',
          elements: [el('knob_sm', 226, 104, 42, 42, 'Vel Gain', '1.0x', { norm: 0.5, fillColor: col, _featKey: 'feat_velocity_cv' })],
          rimJacks: [jack('out', 'cv', 'cv:velocity (Energia)', 98, 'Velocita\' movimento 0-1', null)], innerBlocks: [] },
        { key: 'feat_midi_cc_bridge', label: 'Bridge MIDI CC Diretto', desc: 'Invia direttamente CC MIDI mappabili verso synth esterni o DAW.',
          elements: [el('toggle', 150, 108, 118, 22, 'MIDI CC Out', 'ON/OFF', { fillColor: col, _featKey: 'feat_midi_cc_bridge' })],
          rimJacks: [jack('out', 'midi', 'midi:cc_out (MIDI CC)', 112, 'Flusso MIDI CC da AI', null)], innerBlocks: [] }
      );
    }

    if (c.category === 'STRUMENTI' || c.id === 'ins-synth-va' || c.id === 'ins-felt-piano' || c.id === 'ins-drum-analog' || c.id === 'ins-daisy-drum' || c.id === 'ins-karplus-pluck' || c.id === 'ins-theremin-3d') {
      feats.push(
        { key: 'feat_sub_osc', label: 'Sub-Oscillatore (-1 Ottava)', desc: 'Aggiunge corpo sui bassi e livello Sub dedicato.',
          elements: [el('knob_sm', 18, 104, 44, 44, 'Sub -1 Oct', '35 %', { norm: 0.35, fillColor: col, _featKey: 'feat_sub_osc' })],
          rimJacks: [],
          innerBlocks: [{ id: 'blk_feat_sub_' + Date.now(), label: 'Sub-Oscillatore -1 Oct', faustCode: 'Onda quadra/seno sotto-ottava per corpo sui bassi', colour: '#D67248', _featKey: 'feat_sub_osc', params: [{ key: 'sub_lvl', label: 'Sub Level', valueText: '35 %', norm: 0.35, isExposed: true }] }] },
        { key: 'feat_lfo_mod', label: 'LFO Interno + Ingresso CV Pitch', desc: 'Vibrato/modulazione autonoma + ingresso CV Pitch esterno.',
          elements: [el('knob_sm', 74, 104, 44, 44, 'LFO Depth', '25 %', { norm: 0.25, fillColor: col, _featKey: 'feat_lfo_mod' })],
          rimJacks: [jack('in', 'cv', 'cv:pitch_mod (Pitch CV)', 88, 'Modulazione pitch esterna', null)],
          innerBlocks: [{ id: 'blk_feat_lfo_' + Date.now(), label: 'Micro LFO Vibrato', faustCode: 'Modulazione pitch/timbro ciclica', colour: '#9A6644', _featKey: 'feat_lfo_mod', params: [{ key: 'rate', label: 'Rate', valueText: '3.2 Hz', norm: 0.32, isExposed: false }] }] },
        { key: 'feat_tape_sat', label: 'Saturazione Analogica Calda', desc: 'Stadio finale tanh con controllo Drive per punch e armoniche.',
          elements: [el('knob_sm', 130, 104, 44, 44, 'Warm Drive', '18 %', { norm: 0.18, fillColor: col, _featKey: 'feat_tape_sat' })],
          rimJacks: [],
          innerBlocks: [{ id: 'blk_feat_sat_' + Date.now(), label: 'Saturatore Tape Tanh', faustCode: 'Compressione morbida e calore analogico', colour: '#B8433E', _featKey: 'feat_tape_sat', params: [{ key: 'drive', label: 'Drive', valueText: '18 %', norm: 0.18, isExposed: true }] }] }
      );
    }

    if (c.category === 'EFFETTI' || c.nodeType === 'NestedEffect') {
      feats.push(
        { key: 'feat_sidechain_duck', label: 'Sidechain Ducking Input', desc: 'Riduce l\'effetto/volume su trigger ritmico esterno (kick/voce).',
          elements: [el('knob_sm', 18, 100, 44, 44, 'Duck Amt', '40 %', { norm: 0.40, fillColor: col, _featKey: 'feat_sidechain_duck' })],
          rimJacks: [jack('in', 'trig', 'trig:sidechain (Duck)', 82, 'Trigger sidechain', null)], innerBlocks: [] },
        { key: 'feat_stereo_width', label: 'Stereo Width & M/S', desc: 'Allarga o centra l\'immagine stereo finale.',
          elements: [el('knob_sm', 74, 100, 44, 44, 'Width', '120 %', { norm: 0.60, fillColor: col, _featKey: 'feat_stereo_width' })],
          rimJacks: [], innerBlocks: [] },
        { key: 'feat_cv_mix', label: 'Modulazione CV su Mix/Param', desc: 'Permette a Mani AI, LFO o Env Follower di controllare il Mix.',
          elements: [],
          rimJacks: [jack('in', 'cv', 'cv:mix (Mix CV)', 96, 'Controllo CV Mix/Depth', null)], innerBlocks: [] }
      );
    }

    if (c.category === 'BUDDY' || c.id.startsWith('util-') || c.id === 'ut-looper-tape' || c.id === 'ut-scale-lock' || c.id === 'node-song-mixer') {
      feats.push(
        { key: 'feat_humanize_swing', label: 'Humanize & Micro-Swing', desc: 'Aggiunge variazione temporale e dinamica naturale alle note.',
          elements: [el('knob_sm', 18, 104, 44, 44, 'Swing', '54 %', { norm: 0.54, fillColor: col, _featKey: 'feat_humanize_swing' })],
          rimJacks: [], innerBlocks: [] },
        { key: 'feat_prob_gate', label: 'Probabilita\' & Euclidean Mute', desc: 'Controlla la probabilita\' di uscita di ogni step/trigger.',
          elements: [el('knob_sm', 74, 104, 44, 44, 'Prob %', '85 %', { norm: 0.85, fillColor: col, _featKey: 'feat_prob_gate' })],
          rimJacks: [jack('in', 'cv', 'cv:prob (Prob CV)', 92, 'Probabilita\' esterna', null)], innerBlocks: [] },
        { key: 'feat_clock_div', label: 'Clock Divider / Multiplier', desc: 'Divide o moltiplica il tempo (/2, x1, x2) per poliritmi.',
          elements: [el('knob_sm', 130, 104, 44, 44, 'Clock Div', 'x1', { norm: 0.50, fillColor: col, _featKey: 'feat_clock_div' })],
          rimJacks: [jack('out', 'trig', 'trig:clock_div (Sync)', 96, 'Clock diviso out', null)], innerBlocks: [] }
      );
    }

    return feats;
  }

  function isFeatureActive(featKey) {
    const inElems = (cardState.elements || []).some(x => x._featKey === featKey);
    const inJacks = (cardState.rimJacks || []).some(x => x._featKey === featKey);
    const inBlks  = (cardState.innerBlocks || []).some(x => x._featKey === featKey);
    return inElems || inJacks || inBlks;
  }

  function toggleOptionalFeature(featKey) {
    const c = library.find(x => x.id === currentId);
    const feat = getOptionalFeaturesFor(c).find(f => f.key === featKey);
    if (!feat) return;

    if (isFeatureActive(featKey)) {
      cardState.elements = (cardState.elements || []).filter(x => x._featKey !== featKey);
      cardState.rimJacks = (cardState.rimJacks || []).filter(x => x._featKey !== featKey);
      cardState.innerBlocks = (cardState.innerBlocks || []).filter(x => x._featKey !== featKey);
      showToast(`➖ Rimossa funzione: ${feat.label}`);
    } else {
      (feat.elements || []).forEach(it => cardState.elements.push(JSON.parse(JSON.stringify(Object.assign({}, it, { id: `el_feat_${Date.now()}_${Math.random().toString(36).slice(2,6)}`, _featKey: featKey })))));
      (feat.rimJacks || []).forEach(jk => cardState.rimJacks.push(JSON.parse(JSON.stringify(Object.assign({}, jk, { id: `jk_feat_${Date.now()}_${Math.random().toString(36).slice(2,6)}`, _featKey: featKey })))));
      (feat.innerBlocks || []).forEach(bk => cardState.innerBlocks.push(JSON.parse(JSON.stringify(Object.assign({}, bk, { _featKey: featKey })))));
      showToast(`➕ Aggiunta funzione: ${feat.label}`);
    }
    commitCurrent();
    markDirty();
    persistLocal();
    renderRimJacks();
    renderElements();
    updateSummary();
    renderOptionalFeaturesPanel(c);
  }

  function renderOptionalFeaturesPanel(c) {
    const box = document.getElementById('pluginExtraFeaturesBox');
    if (!box) return;
    const feats = getOptionalFeaturesFor(c);
    if (!feats.length) {
      box.innerHTML = '<div style="font-size:10px; color:var(--ink-muted); font-style:italic;">Nessuna espansione predefinita per questo modulo base.</div>';
      return;
    }
    box.innerHTML = feats.map(f => {
      const on = isFeatureActive(f.key);
      return `
        <div style="display:flex; align-items:center; justify-content:space-between; gap:6px; padding:6px 8px; margin-bottom:5px; border:1.6px solid var(--ink); border-radius:7px; background:${on ? '#E6F4EA' : '#FFFDF7'};">
          <div style="min-width:0;">
            <div style="font-size:10.5px; font-weight:900; color:var(--ink);">${f.label}</div>
            <div style="font-size:9px; color:#524940; line-height:1.25;">${f.desc}</div>
          </div>
          <button class="tool-btn" data-feat="${f.key}" style="flex-shrink:0; font-size:9.5px; padding:3px 7px; background:${on ? '#E76F6F' : '#8FB996'}; color:#1F1A17;">
            ${on ? '✕ Togli' : '+ Aggiungi'}
          </button>
        </div>`;
    }).join('');
    box.querySelectorAll('[data-feat]').forEach(btn => {
      btn.onclick = () => toggleOptionalFeature(btn.dataset.feat);
    });
  }

  function toHex6(c) {
    return /^#[0-9a-f]{6}$/i.test(c) ? c : '#C95A42';
  }

  // ---------------------------------------------------------------------------
  // Operazioni di Riordino, Creazione, Duplicazione, Cartelle e Salvataggio
  // ---------------------------------------------------------------------------
  function moveItem(id, delta) {
    commitCurrent();
    const i = library.findIndex(x => x.id === id);
    if (i < 0) return;
    const cat = library[i].category;
    const isVoice = !!library[i].isDrumSingleVoice;
    let j = i + delta;
    while (j >= 0 && j < library.length && (library[j].category !== cat || !!library[j].isDrumSingleVoice !== isVoice)) {
      j += delta;
    }
    if (j < 0 || j >= library.length) return;
    [library[i], library[j]] = [library[j], library[i]];
    markDirty();
    persistLocal();
    renderTree();
  }

  function newComponent(cat) {
    commitCurrent();
    const id = `custom-${Date.now()}`;
    const defCol = CATEGORIES.find(x => x.key === cat)?.headerBg || '#C95A42';
    const isFx = (cat === 'EFFETTI');
    const w = 295, h = 195;
    const mL = isFx ? 10 : 36, mR = isFx ? 10 : 18, yP = isFx ? 62 : 66;
    const pDefs = [{ key: 'vol', label: 'Volume', valueText: '100 %', norm: 0.67 }];
    library.push(comp({
      id,
      category: cat,
      subfolder: 'Personalizzati',
      name: 'Nuovo ' + cat.slice(0, -1),
      subtitle: 'Componente personalizzato per MiMO HUB',
      hint: 'Clicca per progettare layout e funzioni',
      nodeType: cat === 'MODULI' ? 'HardwareModule' : (isFx ? 'NestedEffect' : 'InstrumentNode'),
      colorHex: defCol,
      width: w,
      height: h,
      moduleFunctionNote: 'Spiega qui cosa deve fare questo nuovo componente quando verrà inserito nell\'HUB...',
      elements: hubKnobs(pDefs, w, mL, mR, yP, defCol),
      rimJacks: isFx ? stdFxJacks(w, h, pDefs, mL, mR) : stdInstJacks(w, h, pDefs, mL, mR)
    }));
    markDirty();
    persistLocal();
    openComponent(id);
  }

  function duplicateCurrent() {
    if (!currentId) return;
    commitCurrent();
    const src = library.find(x => x.id === currentId);
    if (!src) return;
    const copy = JSON.parse(JSON.stringify(src));
    copy.id = `${src.id}-custom-${Date.now() % 10000}`;
    copy.name = `${src.name} (Custom)`;
    library.splice(library.indexOf(src) + 1, 0, copy);
    markDirty();
    persistLocal();
    openComponent(copy.id);
    showToast('⧉ Copia Custom creata nella Sidebar');
  }

  function deleteCurrent() {
    if (!currentId) return;
    const c = library.find(x => x.id === currentId);
    if (!c || !confirm(`Eliminare "${c.name}" dalla libreria?`)) return;
    library = library.filter(x => x.id !== currentId);
    currentId = null;
    markDirty();
    persistLocal();
    if (library.length > 0) openComponent(library[0].id);
    else renderTree();
  }

  async function saveChangesDiff() {
    commitCurrent();
    const diff = computeDiff();
    const totalChanges = diff.added.length + diff.modified.length + diff.removed.length;

    if (totalChanges === 0) {
      showToast('ℹ️ Nessuna modifica rilevata rispetto alla libreria originale.');
      return;
    }

    const payload = JSON.stringify({
      mimo_diff_version: 1,
      generated_at: new Date().toISOString(),
      summary: {
        total_changes: totalChanges,
        modified_count: diff.modified.length,
        added_count: diff.added.length,
        removed_count: diff.removed.length
      },
      modified_components: diff.modified,
      added_components: diff.added,
      removed_components: diff.removed
    }, null, 2);

    try {
      if (window.showSaveFilePicker) {
        const handle = await window.showSaveFilePicker({
          suggestedName: 'mimo_designer_changes.json',
          types: [{ description: 'MiMO Designer Changes Diff JSON', accept: { 'application/json': ['.json'] } }]
        });
        const w = await handle.createWritable();
        await w.write(payload);
        await w.close();
      } else {
        const a = document.createElement('a');
        a.href = URL.createObjectURL(new Blob([payload], { type: 'application/json' }));
        a.download = 'mimo_designer_changes.json';
        a.click();
      }
      dirty = false;
      const b = document.getElementById('libSaveBtn');
      if (b) b.style.background = '#8FB996';
      showToast(`⚡ Salvate ${totalChanges} modifiche in mimo_designer_changes.json!`);
    } catch (e) {
      if (e.name !== 'AbortError') alert('Errore salvataggio diff: ' + e.message);
    }
  }

  async function saveLibrary() {
    commitCurrent();
    persistLocal();
    const payload = JSON.stringify({
      mimo_library_version: 2,
      hub_target: 'mimo_hub_juce',
      saved_at: new Date().toISOString(),
      categories: CATEGORIES.map(c => c.key),
      components: library
    }, null, 2);

    try {
      if (window.showSaveFilePicker) {
        const handle = await window.showSaveFilePicker({
          suggestedName: 'mimo_components.json',
          types: [{ description: 'MiMO HUB Library JSON', accept: { 'application/json': ['.json'] } }]
        });
        const w = await handle.createWritable();
        await w.write(payload);
        await w.close();
      } else {
        const a = document.createElement('a');
        a.href = URL.createObjectURL(new Blob([payload], { type: 'application/json' }));
        a.download = 'mimo_components.json';
        a.click();
      }

      // Se ci sono modifiche rispetto alla baseline, scarica automaticamente anche il diff
      const diff = computeDiff();
      if (diff.added.length > 0 || diff.modified.length > 0 || diff.removed.length > 0) {
        const diffPayload = JSON.stringify({
          mimo_diff_version: 1,
          generated_at: new Date().toISOString(),
          summary: {
            total_changes: diff.added.length + diff.modified.length + diff.removed.length,
            modified_count: diff.modified.length,
            added_count: diff.added.length,
            removed_count: diff.removed.length
          },
          modified_components: diff.modified,
          added_components: diff.added,
          removed_components: diff.removed
        }, null, 2);
        const aDiff = document.createElement('a');
        aDiff.href = URL.createObjectURL(new Blob([diffPayload], { type: 'application/json' }));
        aDiff.download = 'mimo_designer_changes.json';
        aDiff.click();
      }

      dirty = false;
      const b = document.getElementById('libSaveBtn');
      if (b) b.style.background = '#8FB996';
      showToast('💾 Salvato in mimo_components.json e scaricato diff mimo_designer_changes.json!');
    } catch (e) {
      if (e.name !== 'AbortError') alert('Errore salvataggio: ' + e.message);
    }
  }

  function importLibrary(file) {
    const r = new FileReader();
    r.onload = () => {
      try {
        const data = JSON.parse(r.result);
        library = data.components || data;
        currentId = null;
        captureBaseline();
        persistLocal();
        if (library.length > 0) openComponent(library[0].id);
        showToast(`📂 Caricati ${library.length} componenti`);
      } catch (e) {
        alert('File JSON non valido');
      }
    };
    r.readAsText(file);
  }

  function resetLibrary() {
    if (!confirm('Ripristinare tutti i componenti fedeli all\'HUB originale di MiMO?')) return;
    library = defaultLibrary();
    currentId = null;
    captureBaseline();
    persistLocal();
    openComponent(library[0].id);
    showToast('↺ Libreria ripristinata ai valori originali dell\'HUB');
  }

  // ---------------------------------------------------------------------------
  // Rendering Sidebar identica a SidebarComponent.cpp dell'HUB
  // ---------------------------------------------------------------------------
  function renderTree() {
    const box = document.getElementById('libTree');
    if (!box) return;
    const viewMode = document.getElementById('libViewMode')?.value || 'hub';
    const rawQ = (document.getElementById('libSearchInput')?.value || '').trim().toLowerCase();
    const clrBtn = document.getElementById('libSearchClear');
    if (clrBtn) clrBtn.style.display = rawQ ? 'inline-block' : 'none';
    let html = '';

    if (rawQ) {
      const matches = library.filter(c =>
        (c.name || '').toLowerCase().includes(rawQ) ||
        (c.sidebarTitle || '').toLowerCase().includes(rawQ) ||
        (c.id || '').toLowerCase().includes(rawQ) ||
        (c.category || '').toLowerCase().includes(rawQ) ||
        (c.subfolder || '').toLowerCase().includes(rawQ) ||
        (c.hint || '').toLowerCase().includes(rawQ) ||
        (c.subtitle || '').toLowerCase().includes(rawQ)
      );
      if (matches.length === 0) {
        box.innerHTML = `<div style="padding:14px 8px; text-align:center; font-size:11px; color:#524940;">
          Nessun plugin trovato per "<b>${rawQ}</b>"<br>
          <button id="libSearchEmptyReset" class="tool-btn" style="margin-top:6px; background:#5FB7D4;">Reset ricerca</button>
        </div>`;
        const rb = document.getElementById('libSearchEmptyReset');
        if (rb) rb.onclick = () => { document.getElementById('libSearchInput').value = ''; renderTree(); };
        return;
      }
      html += `<div style="font-size:9.5px; font-weight:900; color:#524940; padding:2px 4px 4px;">${matches.length} plugin trovati</div>`;
      matches.forEach(item => {
        html += renderHubSidebarCard(item, []);
      });
      box.innerHTML = html;
      return;
    }

    CATEGORIES.forEach(cat => {
      const allCatItems = library.filter(c => c.category === cat.key);
      // Nell'HUB il contatore di STRUMENTI conta i 5 strumenti principali (le 8 voci singole sono nel dropdown)
      const mainItems = allCatItems.filter(c => !c.isDrumSingleVoice);
      const singleVoices = allCatItems.filter(c => c.isDrumSingleVoice);
      const isOpen = !collapsed.has(cat.key);

      html += `
        <div class="hub-sec-hdr" style="background:${cat.headerBg}B8;" data-toggle="${cat.key}">
          <span>${isOpen ? 'v' : '>'}&nbsp;&nbsp;${cat.label} (${mainItems.length})</span>
          <span class="hub-sec-add" data-new="${cat.key}" title="Aggiungi nuovo componente in ${cat.label}">+ Nuovo</span>
        </div>`;

      if (!isOpen) return;

      html += `<div class="hub-sec-body">`;

      if (viewMode === 'folders') {
        const folders = [...new Set(mainItems.map(c => c.subfolder || 'Generale'))];
        folders.forEach(f => {
          const fkey = `${cat.key}/${f}`;
          const fopen = !collapsed.has(fkey);
          html += `
            <div class="hub-folder-row" data-toggle="${fkey}">
              <span>${fopen ? '▾' : '▸'} 📁 ${f}</span>
              <span class="hub-card-tools">
                <button data-frename="${fkey}" title="Rinomina cartella">✎</button>
              </span>
            </div>`;
          if (!fopen) return;
          mainItems.filter(c => (c.subfolder || 'Generale') === f).forEach(item => {
            html += renderHubSidebarCard(item, singleVoices);
          });
        });
      } else {
        mainItems.forEach(item => {
          html += renderHubSidebarCard(item, singleVoices);
        });
      }

      html += `</div>`;
    });

    box.innerHTML = html;
  }

  function renderHubSidebarCard(item, singleVoices) {
    const isActive = (item.id === currentId);
    const isDrumKit = (item.id === 'ins-drum-analog' && singleVoices.length > 0);
    const subLine = (item.category === 'STRUMENTI') ? (item.subfolder || item.hint) : (item.hint || item.subtitle);

    let out = `
      <div class="hub-item-card ${isActive ? 'active' : ''}" style="background:linear-gradient(0deg, ${item.colorHex}75, ${item.colorHex}75), #F9F4E8;" data-open="${item.id}">
        <div class="hub-item-main">
          <div class="hub-item-title">${item.sidebarTitle || item.name}</div>
          <div class="hub-item-sub">${subLine}</div>
        </div>
        <div class="hub-item-right">
          ${isDrumKit ? `
            <button class="hub-voices-btn ${drumVoicesOpen ? 'open' : ''}" data-togglevoices="1">
              ${drumVoicesOpen ? `v Voci (${singleVoices.length})` : '&gt; Voci Singole'}
            </button>
          ` : `<span class="hub-drag-lbl">${item.category === 'MODULI' ? '● Attivo' : 'Trascina'}</span>`}
          <span class="hub-card-tools">
            <button data-up="${item.id}" title="Sposta su">▲</button>
            <button data-down="${item.id}" title="Sposta giù">▼</button>
          </span>
        </div>
      </div>`;

    if (isDrumKit && drumVoicesOpen) {
      singleVoices.forEach(sv => {
        const svActive = (sv.id === currentId);
        out += `
          <div class="hub-item-card hub-voice-card ${svActive ? 'active' : ''}" style="background:linear-gradient(0deg, ${sv.colorHex}60, ${sv.colorHex}60), #F9F4E8;" data-open="${sv.id}">
            <div class="hub-item-main">
              <div class="hub-item-title">- ${sv.name}</div>
              <div class="hub-item-sub">${sv.hint}</div>
            </div>
            <div class="hub-item-right">
              <span class="hub-drag-lbl">Voce</span>
              <span class="hub-card-tools">
                <button data-up="${sv.id}" title="Sposta su">▲</button>
                <button data-down="${sv.id}" title="Sposta giù">▼</button>
              </span>
            </div>
          </div>`;
      });
    }

    return out;
  }

  function onTreeClick(e) {
    const t = e.target.closest('[data-toggle],[data-new],[data-open],[data-up],[data-down],[data-togglevoices],[data-frename]');
    if (!t) return;
    e.stopPropagation();
    const d = t.dataset;

    if (d.togglevoices) {
      drumVoicesOpen = !drumVoicesOpen;
      renderTree();
      return;
    }
    if (d.new) return newComponent(d.new);
    if (d.up) return moveItem(d.up, -1);
    if (d.down) return moveItem(d.down, 1);
    if (d.frename) {
      const [cat, oldName] = d.frename.split('/');
      const n = prompt('Nuovo nome sottocartella:', oldName);
      if (n && n !== oldName) {
        commitCurrent();
        library.forEach(c => { if (c.category === cat && c.subfolder === oldName) c.subfolder = n; });
        markDirty(); persistLocal(); renderTree();
      }
      return;
    }
    if (d.toggle) {
      if (collapsed.has(d.toggle)) collapsed.delete(d.toggle);
      else collapsed.add(d.toggle);
      renderTree();
      return;
    }
    if (d.open) return openComponent(d.open);
  }

  // ---------------------------------------------------------------------------
  // Modale SUB-CANVAS A NODI MICRO-DSP (Replica 1:1 di CanvasRenderer::paintNestedModal)
  // ---------------------------------------------------------------------------
  function buildSubCanvasModal() {
    const modal = document.createElement('div');
    modal.id = 'hubSubCanvasModal';
    modal.style.cssText = 'display:none; position:fixed; inset:0; background:rgba(31,26,23,0.72); z-index:9000; padding:24px; align-items:center; justify-content:center;';
    document.body.appendChild(modal);
  }

  window.toggleSubCanvasModal = function () {
    const modal = document.getElementById('hubSubCanvasModal');
    if (!modal) return;
    if (modal.style.display === 'flex') {
      modal.style.display = 'none';
      return;
    }
    renderSubCanvasModal();
    modal.style.display = 'flex';
  };

  function renderSubCanvasModal() {
    const modal = document.getElementById('hubSubCanvasModal');
    if (!modal) return;
    const blocks = cardState.innerBlocks || [];

    modal.innerHTML = `
      <div style="width:95%; max-width:1180px; height:86vh; background:#F3ECDC; border:3px solid #1F1A17; border-radius:12px; box-shadow:8px 10px 0 rgba(31,26,23,0.95); display:flex; flex-direction:column; padding:16px; position:relative; overflow:hidden;">
        <!-- Header Sub-Canvas -->
        <div style="display:flex; justify-content:space-between; align-items:flex-start; border-bottom:2px dashed rgba(31,26,23,0.25); padding-bottom:10px; margin-bottom:12px;">
          <div>
            <div style="font-size:17px; font-weight:900; color:#1F1A17;">SUB-CANVAS A NODI DSP: ${cardState.name}</div>
            <div style="font-size:11.5px; color:#6E6359; font-weight:700;">Flusso del segnale a nodi (INGRESSO ➔ Blocchi DSP Faust collegati da cavi IN/OUT ➔ USCITA). Clicca "[*] Nel Canvas" per esporre una manopola sulla card.</div>
          </div>
          <div style="display:flex; gap:6px;">
            <button class="tool-btn" style="background:#8FB996; padding:6px 12px;" onclick="window.syncSubCanvasToFaceplate()">✅ Applica & Torna al Canvas</button>
            <button class="tool-btn" style="background:#E76F6F; color:#FFF; padding:6px 12px;" onclick="window.toggleSubCanvasModal()">✕ Chiudi</button>
          </div>
        </div>

        <!-- Corpo Sub-Canvas -->
        <div style="flex:1; display:grid; grid-template-columns:165px 1fr 145px 250px; gap:12px; align-items:center; overflow-y:auto;">
          <!-- INGRESSO NODO -->
          <div style="background:rgba(233,185,73,0.52); border:2px solid #1F1A17; border-radius:8px; padding:10px; height:140px; display:flex; flex-direction:column; justify-content:space-between;">
            <div style="font-size:12px; font-weight:900;">INGRESSO NODO</div>
            <div style="font-size:9.5px; line-height:1.4;">Riceve dal Canvas:<br>• TRIG / Impulsi<br>• MIDI / Note<br>• Audio / CV</div>
            <div style="text-align:right; font-size:9px; font-weight:900;">OUT ●</div>
          </div>

          <!-- Catena Blocchi Faust Interni -->
          <div style="display:flex; gap:14px; align-items:center; overflow-x:auto; padding:10px 4px;">
            ${blocks.length === 0 ? `<div style="font-size:12px; font-weight:800; color:#6E6359; margin:auto;">Nessuno stadio interno. Clicca un nodo nella Libreria Micro-DSP a destra per aggiungerlo!</div>` :
              blocks.map((b, bi) => `
                <div style="min-width:235px; background:linear-gradient(0deg, ${b.colour || cardState.colorHex}55, ${b.colour || cardState.colorHex}55), #F9F4E8; border:2px solid #1F1A17; border-radius:8px; padding:8px; position:relative;">
                  <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:4px;">
                    <span style="background:${b.colour || cardState.colorHex}; color:#FFF; font-size:8px; font-weight:900; padding:2px 6px; border-radius:4px;">STADIO DSP ${bi + 1}</span>
                    <button class="tool-btn" style="padding:1px 6px; background:#E76F6F; color:#FFF;" onclick="window.removeSubBlock(${bi})">X</button>
                  </div>
                  <input type="text" value="${b.label}" oninput="cardState.innerBlocks[${bi}].label=this.value; window.markLibDirty();" style="margin-bottom:4px; font-size:11.5px; font-weight:900;">
                  <input type="text" value="${b.faustCode || ''}" oninput="cardState.innerBlocks[${bi}].faustCode=this.value; window.markLibDirty();" placeholder="Spiegazione didattica dello stadio..." style="margin-bottom:8px; font-size:9.5px; font-style:italic; background:#F3ECDC;">
                  <div style="display:flex; gap:8px; justify-content:space-around;">
                    ${(b.params || []).map((p, pi) => `
                      <div style="display:flex; flex-direction:column; align-items:center; background:rgba(255,255,255,0.55); border:1px solid #1F1A17; border-radius:6px; padding:4px; flex:1;">
                        <input type="text" value="${p.label}" oninput="cardState.innerBlocks[${bi}].params[${pi}].label=this.value; window.markLibDirty();" style="text-align:center; font-size:9.5px; padding:2px; margin-bottom:2px;">
                        <input type="text" value="${p.valueText || ''}" oninput="cardState.innerBlocks[${bi}].params[${pi}].valueText=this.value; window.markLibDirty();" style="text-align:center; font-size:8.5px; padding:2px; margin-bottom:4px; color:#6E6359;">
                        <button class="tool-btn" style="width:100%; justify-content:center; font-size:8.5px; padding:3px; background:${p.isExposed ? '#8FB996' : '#F3ECDC'};" onclick="window.toggleExposeParam(${bi},${pi})">
                          ${p.isExposed ? '[*] Nel Canvas' : '[ ] Solo Qui'}
                        </button>
                      </div>
                    `).join('')}
                  </div>
                </div>
              `).join('<div style="font-size:18px; font-weight:900;">➔</div>')}
          </div>

          <!-- USCITA NODO -->
          <div style="background:rgba(143,185,150,0.52); border:2px solid #1F1A17; border-radius:8px; padding:10px; height:120px; display:flex; flex-direction:column; justify-content:space-between;">
            <div style="font-size:12px; font-weight:900;">USCITA NODO</div>
            <div style="font-size:9.5px; line-height:1.4;">Invia al Canvas:<br>• Audio Stereo Out<br>• Striscia VU Meter</div>
            <div style="font-size:9px; font-weight:900;">● IN</div>
          </div>

          <!-- LIBRERIA NODI MICRO-DSP (Destra) -->
          <div style="background:#F9F4E8; border:2px solid #1F1A17; border-radius:8px; padding:8px; height:100%; overflow-y:auto;">
            <div style="font-size:11.5px; font-weight:900; margin-bottom:2px;">LIBRERIA NODI MICRO-DSP</div>
            <div style="font-size:9px; color:#6E6359; margin-bottom:6px;">Clicca un nodo per inserirlo nella catena:</div>
            ${MICRO_DSP_PALETTE.map((pb, idx) => `
              <div onclick="window.addMicroDspBlock(${idx})" style="background:linear-gradient(0deg, ${pb.colour}65, ${pb.colour}65), #F9F4E8; border:1.5px solid #1F1A17; border-radius:6px; padding:5px 7px; margin-bottom:5px; cursor:pointer;">
                <div style="font-size:10px; font-weight:900; color:#1F1A17;">+ ${pb.label}</div>
                <div style="font-size:8.5px; color:#524940;">${pb.faustCode}</div>
              </div>
            `).join('')}
          </div>
        </div>
      </div>`;
  }

  window.addMicroDspBlock = function (idx) {
    const pb = MICRO_DSP_PALETTE[idx];
    if (!pb) return;
    if (!cardState.innerBlocks) cardState.innerBlocks = [];
    const copy = JSON.parse(JSON.stringify(pb));
    copy.id = `b_${Date.now()}`;
    cardState.innerBlocks.push(copy);
    markDirty();
    renderSubCanvasModal();
  };

  window.removeSubBlock = function (bi) {
    cardState.innerBlocks.splice(bi, 1);
    markDirty();
    renderSubCanvasModal();
  };

  window.toggleExposeParam = function (bi, pi) {
    const p = cardState.innerBlocks[bi]?.params?.[pi];
    if (!p) return;
    p.isExposed = !p.isExposed;
    markDirty();
    renderSubCanvasModal();
  };

  window.syncSubCanvasToFaceplate = function () {
    saveHistoryState();
    const exposed = [];
    (cardState.innerBlocks || []).forEach(b => {
      (b.params || []).forEach(p => {
        if (p.isExposed) exposed.push(Object.assign({}, p, { _blkId: b.id }));
      });
    });

    if (exposed.length > 0) {
      const nonKnobs = cardState.elements.filter(e => !e.type.startsWith('knob_') && e.type !== 'mod_wheel');
      const isFx = cardState.nodeType === 'NestedEffect';
      const w = cardState.faceplateWidth || 295;
      const h = cardState.faceplateHeight || 195;
      const mL = isFx ? 10 : 36, mR = isFx ? 10 : 18, yP = isFx ? 62 : 66;
      const newKnobs = hubKnobs(exposed, w, mL, mR, yP, cardState.colorHex, { knobH: isFx ? 88 : 84 });
      cardState.elements = [...nonKnobs, ...newKnobs];
      // Rigenera anche i pin param:* sul bordo inferiore in base alle nuove manopole esposte
      const nonParamJacks = (cardState.rimJacks || []).filter(j => !(j.side === 'bottom' && String(j.label || '').startsWith('param:')));
      const pJacks = knobParamPins(exposed, w, h, mL, mR, isFx ? null : 'direct');
      cardState.rimJacks = [...nonParamJacks, ...pJacks];
      renderElements();
      renderRimJacks();
      updateInspector();
      showToast(`🔬 Sincronizzate ${exposed.length} manopole esposte dal Sub-Canvas!`);
    }
    window.toggleSubCanvasModal();
  };

  // ---------------------------------------------------------------------------
  // Montaggio UI & Stili Sidebar dell'HUB
  // ---------------------------------------------------------------------------
  function mount() {
    const style = document.createElement('style');
    style.textContent = `
      .lib-panel { margin-bottom: 12px; }
      #libTree {
        background: #F3ECDC;
        border: 2px solid #1F1A17;
        border-radius: 8px;
        padding: 6px;
        max-height: 390px;
        overflow-y: auto;
      }
      .hub-sec-hdr {
        display: flex; align-items: center; justify-content: space-between;
        height: 30px; padding: 0 9px; margin: 5px 0 3px 0;
        border: 1.6px solid #1F1A17; border-radius: 6px;
        font-size: 11.5px; font-weight: 900; color: #1F1A17;
        cursor: pointer;
      }
      .hub-sec-add {
        font-size: 9px; font-weight: 900; background: #F9F4E8;
        border: 1.2px solid #1F1A17; border-radius: 4px; padding: 1px 6px;
      }
      .hub-sec-add:hover { background: #E9B949; color: #FFF; }
      .hub-sec-body {
        background: rgba(249,244,232,0.65);
        border: 1.2px solid rgba(31,26,23,0.35);
        border-radius: 6px;
        padding: 4px;
        margin-bottom: 6px;
      }
      .hub-folder-row {
        display: flex; align-items: center; justify-content: space-between;
        padding: 3px 6px; font-size: 10px; font-weight: 900; color: #524940;
        cursor: pointer;
      }
      .hub-item-card {
        display: flex; align-items: center; justify-content: space-between;
        min-height: 36px; padding: 4px 7px; margin: 3px 0;
        border: 1.4px solid #1F1A17; border-radius: 6px;
        cursor: pointer; transition: transform 0.08s, box-shadow 0.08s;
      }
      .hub-item-card:hover { transform: translateX(1px); }
      .hub-item-card.active {
        outline: 2.5px solid #E76F6F;
        box-shadow: 0 0 0 2px #FFF inset, 2px 3px 0 #1F1A17;
      }
      .hub-voice-card { margin-left: 12px; min-height: 32px; }
      .hub-item-main { flex: 1; min-width: 0; padding-right: 4px; }
      .hub-item-title { font-size: 11px; font-weight: 900; color: #1F1A17; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
      .hub-item-sub { font-size: 8.8px; font-weight: 600; color: #4A423B; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
      .hub-item-right { display: flex; align-items: center; gap: 4px; flex-shrink: 0; }
      .hub-drag-lbl { font-size: 8.5px; font-style: italic; font-weight: 700; color: #3D352E; }
      .hub-voices-btn {
        background: #F9F4E8; border: 1.3px solid #1F1A17; border-radius: 4px;
        padding: 2px 5px; font-size: 8.5px; font-weight: 900; cursor: pointer;
      }
      .hub-voices-btn.open { background: #E76F6F; color: #FFF; }
      .hub-card-tools { display: none; gap: 2px; }
      .hub-item-card:hover .hub-card-tools, .hub-folder-row:hover .hub-card-tools { display: flex; }
      .hub-card-tools button {
        border: 1px solid #1F1A17; background: #F9F4E8; border-radius: 3px;
        font-size: 8.5px; padding: 0 3px; cursor: pointer; font-weight: 900;
      }
      .hub-card-tools button:hover { background: #E9B949; color: #FFF; }
    `;
    document.head.appendChild(style);
    buildSubCanvasModal();

    const panel = document.querySelector('.app-layout .panel');
    const wrap = document.createElement('div');
    wrap.className = 'lib-panel';
    wrap.innerHTML = `
      <h2>📚 Sidebar Ufficiale HUB</h2>
      <div style="display:flex; gap:4px; margin-bottom:6px; flex-wrap:wrap;">
        <button id="libSaveBtn" class="tool-btn" style="background:#8FB996;" title="Salva tutto in mimo_components.json e diff in mimo_designer_changes.json">💾 Salva</button>
        <button id="libSaveDiffBtn" class="tool-btn" style="background:#E9B949;" title="Salva solo le modifiche in mimo_designer_changes.json">⚡ Solo Diff</button>
        <button class="tool-btn" id="libDupBtn" title="Crea una copia custom del componente">⧉ Copia</button>
        <button class="tool-btn" id="libDelBtn" style="color:var(--cherry);" title="Elimina componente">🗑️</button>
        <button class="tool-btn" id="libLoadBtn" title="Carica mimo_components.json">📂</button>
        <button class="tool-btn" id="libResetBtn" title="Ripristina catalogo originale HUB">↺</button>
        <input type="file" id="libFileInput" accept=".json" style="display:none">
      </div>
      <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:4px;">
        <label style="margin:0;">Vista lista:</label>
        <select id="libViewMode" style="width:auto; padding:2px 6px; font-size:10px;">
          <option value="hub">Vista Identica HUB (Tendine Ufficiali)</option>
          <option value="folders">Vista per Sottocartelle (Nesting)</option>
        </select>
      </div>
      <div style="display:flex; gap:4px; align-items:center; margin-bottom:6px;">
        <input type="text" id="libSearchInput" placeholder="🔍 Cerca plugin, synth, FX, AI..." style="flex:1; padding:4px 8px; font-size:11px; border:2px solid var(--ink); border-radius:6px; background:#FFF; user-select:text;">
        <button id="libSearchClear" class="tool-btn" style="display:none; padding:3px 7px; background:#E76F6F; color:#FFF;" title="Pulisci ricerca">✕</button>
      </div>
      <div id="libTree"></div>
      <div style="display:flex; align-items:center; justify-content:space-between; gap:6px; margin-top:6px;">
        <label style="margin:0;">Colore Card HUB:</label>
        <input type="color" id="libColorPicker" value="#C95A42" style="width:52px; height:22px; border:2px solid var(--ink); border-radius:5px; padding:0; cursor:pointer;">
      </div>`;
    panel.insertBefore(wrap, panel.firstChild);

    document.getElementById('libTree').addEventListener('click', onTreeClick);
    document.getElementById('libSearchInput').addEventListener('input', renderTree);
    document.getElementById('libSearchClear').onclick = () => {
      document.getElementById('libSearchInput').value = '';
      renderTree();
    };
    document.getElementById('libViewMode').onchange = renderTree;

    // Monta il pannello Funzioni Extra Plugin (Aggiungi / Togli) nella colonna destra
    const rightPanel = document.querySelectorAll('.app-layout .panel')[1];
    if (rightPanel) {
      const featSec = document.createElement('div');
      featSec.style.cssText = 'margin-top:12px; padding-top:10px; border-top:2px dashed rgba(34,29,26,0.2);';
      featSec.innerHTML = '<h2>🧩 Funzioni Extra Plugin (Aggiungi / Togli)</h2><div id="pluginExtraFeaturesBox"></div>';
      rightPanel.insertBefore(featSec, rightPanel.lastElementChild);
    }
    document.getElementById('libSaveBtn').onclick = saveLibrary;
    document.getElementById('libSaveDiffBtn').onclick = saveChangesDiff;
    document.getElementById('libDupBtn').onclick = duplicateCurrent;
    document.getElementById('libDelBtn').onclick = deleteCurrent;
    document.getElementById('libResetBtn').onclick = resetLibrary;
    document.getElementById('libLoadBtn').onclick = () => document.getElementById('libFileInput').click();
    document.getElementById('libFileInput').onchange = e => e.target.files[0] && importLibrary(e.target.files[0]);
    document.getElementById('libColorPicker').oninput = e => {
      cardState.colorHex = e.target.value;
      cardState.colorName = e.target.value;
      const cur = library.find(x => x.id === currentId);
      if (cur) { cur.colorHex = e.target.value; applyHubCardVisuals(cur); }
      markDirty();
      renderElements();
      renderTree();
    };

    ['cfgName', 'cfgSubtitle', 'cfgCategory', 'cfgSubfolder'].forEach(id => {
      const elDom = document.getElementById(id);
      if (elDom) elDom.addEventListener('input', () => { commitCurrent(); markDirty(); renderTree(); });
    });

    window.addEventListener('mouseup', () => {
      if (currentId) { commitCurrent(); persistLocal(); }
    });
  }

  loadLibrary();
  mount();
  if (library.length > 0) openComponent(library[0].id);
})();
