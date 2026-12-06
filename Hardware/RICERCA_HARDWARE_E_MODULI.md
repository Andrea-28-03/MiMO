# Ricerca Hardware, Moduli, Strumenti Elettronici & NIME — MiMO Project

> Documento di riferimento organizzato dagli appunti di ricerca per la progettazione della **parte elettronica**, dei **nuovi moduli hardware** e dell'interazione **HCI / NIME** di MiMO.
> Ogni voce può essere approfondita online all'occorrenza durante lo sviluppo.

---

## 1. Schede Elettroniche, Sensori, Connettori & Componenti (Core Elettronica)

### Microcontrollori, DSP & Piattaforme Audio Embedded
- **Bela** — Piattaforma embedded ultra-low-latency per audio e sensori (BeagleBone based).
- **Electrosmith (Daisy)** — Piattaforma DSP audio embedded (C++, Arduino, Max/MSP gen~, Pure Data).
- **Doppler** — Scheda compatta per strumenti elettronici / LED matrix + microcontroller.
- **Seeed Studio XIAO (modules)** — Microcontrollori ultra-compatti (ESP32-S3, RP2040, SAMD21, nRF52840) + ecosistema di moduli Grove/espansione.
- **M5Stack** — Moduli impilabili basati su ESP32 con schermi, batterie, sensori e connettori standardizzati.
- **Theremino** — Sistema modulare di I/O e sensori per interazione fisica.
- **Tinkerforge** — Sistema modulare hardware (Brick & Bricklet) collegabile via USB/stack.

### Connettori, Visione & Display
- **Pogo pins** — Connettori a molla per aggancio rapido/magnetico tra moduli (alimentazione + dati).
- **Arducam** — Moduli camera compatti per microcontrollori (SPI, I2C, MIPI).
- **Scheda MIPI to USB-C** — Conversione segnale camera MIPI verso USB-C.
- **MIPI to HDMI** — Conversione segnale video/display MIPI verso HDMI.
- **Schermo touch** — Interfacce display tattili integrate nei moduli.

### Sensori, Materiali & Tecniche di Interazione
- **Touch pad** — Superfici capacitive / resistive per controllo espressivo.
- **Conductive Fabric (Tessuti conduttivi)** — *How to Work With Conductive Fabric* (sensori tessili, e-textiles).
- **Arduino Retouch (stile Playtronica)** — Rilevamento capacitivo/tattile su oggetti e corpi conduttivi.
- **Noisy Jelly** — Sensori/interfacce tattili morbide e organiche (gelatina conduttiva).
- **Brain waves (EEG / Biosensori)** — Interfacce neurali / bioelettriche (vedi anche *DIY Neuroscience With Spiker:bit*).
- **Slackline** — Interazione fisica / tensione / equilibrio.

---

## 2. Idee & Spunti per Nuovi Moduli MiMO

### Moduli a Occhio / Visione
- Anthropomorphic Webcam
- Webcam Robotic Eyes
- Camera open source
- Scheda MIPI to USB-C

### Moduli Microfono / Wearable ("Orologio")
- Vinyl watch
- Spy watch
- Thanko (micro-registratori / moduli spia compatti)

### Moduli per Equilibrio / Movimento
- DIY Pendulum (pendolo fisico come sorgente di modulazione / ritmo / LFO fisico)

### Modulo Batteria / Percussione & Acustica
- Microfono a contatto DIY (piezo)
- Preamp (preamplificatore per microfoni a contatto / piezo ad alta impedenza)

---

## 3. Produttori di PCB & Ecosistema Open Source Hardware

### Produttori di PCB (Italia / Europa)
- **Telma** (Vicenza - VI)
- **MD** (LA)
- **Futuranet**
- **Cistelaier**
- **Lombarda Circuiti**
- **Protech Engineering**

### Standard, Licenze & Best Practice Open Source
- **OSHWA (Open Source Hardware Association)** — Best practices e certificazione open hardware.
- **CERN Open Hardware Licence (Open CERN)** — Licenze hardware open source.
- **Open Hardware Explore** — Archivi e progetti open hardware di riferimento.
- **Esempi Open Source citati**:
  - *Orbita Open Source* (sequencer rotante magnetico)
  - *Stampante 3D Fraxinus*

---

## 4. Firmware, Protocolli & Specifiche di Sistema

- **Makernet** — Protocollo/architettura open source per reti di moduli hardware intelligenti e interconnessi.
- **MIDI 2.0**:
  - Guide implementazione (*Come fare un prodotto con MIDI 2.0* — parti 1, 2, 3)
  - *Implementare MIDI 2.0*
  - *MIDI Show*
  - Gestione metadati / *Nome dei parametri* (Property Exchange / Profiles)
  - *Estetica* e design dell'interazione

---

## 5. Sistemi Modulari Hardware (Riferimenti per Architettura & Meccanica)

- **Modulox (Raspiaudio)** — Moduli audio/MIDI componibili.
- **Intech Studio (Grid)** — Controller modulari magnetici con pogo-pin e script Lua/MIDI.
- **Monogram Creative Console** — Moduli magnetici riconfigurabili (slider, dial, orbiter, bottoni).
- **Patchblocks** — Blocchi synth programmabili incastrabili.
- **Modular Things** — Ecosistema open source (MIT/CBA) di moduli hardware programmabili in JS/USB.
- **Pipo Interfaces** — Moduli sensori wireless/OSC/MIDI (Motion, Range, Analog).
- **Audiocubes (Percussa)** — Cubi smart luminosi con rilevamento prossimità tra blocchi.
- **Cubelets / Crowbits / LittleBits / Makertiles / Project Blocks / MCookie Bits / Kano Kits / Pockit** — Sistemi modulari magnetici/a incastro per prototipazione rapida ed educazione.
- **Mover Kit** — Wearable modulare con sensori di movimento e LED.
- **Video MiRage / Social Sequencer / Architones / Zoybar / Minimo Modular Synth**
- **Kit Robotica / Meccanica**: STORMLab (STEM), Bioloid Kit, Pure Modules, Tetrix Prime, Makeblock CyberPi, Crazy Circuit, CyberBricks.

---

## 6. Marchi, Prodotti Commerciali, Vintage & Crowdfunding

### Marchi di Riferimento
- **Major / Synth & Controller**: AKAI, Native Instruments, Pioneer DJ, Roland, KORG, Behringer, Donner, Numark, Elektron, Buchla.
- **Boutique / Innovazione / DIY**: Teenage Engineering, Oxi Instruments, Koma Electronix, Playtronica, 1010music, Resonance Circuits, Phonicbloom, Equis, Artiphon, MIDIS, Monome, AISynth, Stylophone (Dubreq / Conte).
- **Cataloghi**: **SMEM** (Swiss Museum for Electronic Music Instruments — collezione di sintetizzatori più grande al mondo).

### Prodotti Moderni Rilevanti
- **Ableton Move** & **Ableton Push**
- **ROLI Airwave** (visione computerizzata delle mani per controllo espressivo)
- **Teenage Engineering OP-1 / Field / OI**
- **Yamaha SEQTRAK**
- **Leap Motion** (tracking ottico delle mani)
- **Expressive E Osmose** & **Touché** (controllo espressivo multi-dimensionale / MPE)
- **Critter & Guitari Organelle** (synth/processore open Pure Data)
- **Erica Synths EDU DIY Labor** (kit didattico per imparare a progettare synth)

### Prodotti Vintage / Storici di Aziende Famose
- **Alesis AirFX** (effetti controllati a infrarossi in aria)
- **Numark Orbit** (controller DJ wireless con accelerometro)
- **Suzuki Omnichord** (strumplate capacitiva per accordi)
- **Korg Kaossilator** (synth a touchpad X-Y)
- **FX Fidget Spinner NoodleVolt**

### Progetti Kickstarter / Indie Hardware
- **Oddball** (palla percussiva con sensori)
- **DrumPants** (sensori indossabili)
- **Palmband** / **Palmtones**
- **Koma Electronix Chromaplane** (synth elettromagnetico analogico su superficie piana)
- **Audima**
- **Joué Pro** (superficie modulare MPE con pad intercambiabili)
- **Buchla / Sensel Thunder** (superficie sensibile alla pressione ad alta risoluzione)
- **Bangos**
- **Telepathic Instruments Orchid** (synth polifonico per accordi)
- **Nopia** (strumento per armonie/accordi generativi)
- **Chord Machine AKT-0.1** / **Chorda (Artiphon)** / **Arcana Strum** / **LiberLive C1 Stringless Smart Guitar**
- **Chompi** (sampler portatile creativo)
- **Orbita** (sequencer magnetico rotante)
- **Dato Drum** (drum machine collaborativa per tutte le età)
- **Drumbeam** (barra percussiva multi-zona espressiva)
- **Dadamachines** (attuatori robotici MIDI per suonare oggetti reali)

---

## 7. Progetti DIY & Strumenti Sperimentali / Interattivi

- **Terapia / Biosensori / Robotica**: DIY Neuroscience With Spiker:bit, PiStomp (pedaliera Linux/Raspberry Pi), Batteria Robotica, Robotic Mouth, Robot Voice Modulator.
- **Strumenti Ottici / Spaziali / Magnetici**: MIDI Theremin, Laser Harp, SoundBeam, Miso Tune Magnetic.
- **Strumenti Fisici / Tessili / Ibridi**: Multimodal Music Stand, Sound Noise Machine, Musical Painting, Sugarcube, The Onderstrak, Violano-Lilypad, Sinthfonio, KnittedKeyboard II, Makey Makey, Bastl Kastle Drum.
- **Altri Strumenti Sperimentali**: Interactive Instruments, GEP Contraption, Drumbeam, Abacusynth, Midilodica, Gigwiz, Digital Trumpet, Chromachord, Positronic Recursion Studio, Vimana, Hitar, MIDI Cello, MIDI Box.

---

## 8. Software, Sintesi, Visualizzatori, Teoria & Risorse

### Live Coding, Teoria & Sintesi
- **Glicol** & **Gibber** (capire la musica con il codice / live coding)
- **VCV Rack** (sintesi modulare virtuale / apprendimento)
- **Google Magenta** (musica e IA)
- **ACE Studio** (canto generato da IA)
- **Altri software / tool**: Pitch Shifter, Polyflous, Whyrled, Midistrata, Beat Scholar, Tritonet, Musica e colori e ritmo.

### Visualizzatori Grafici Audio
- **Hydra** (live coding visual synth)
- **Audioscope**

### Strumenti Web & Aggregatori
- **Web Synths Collection** / GitHub aggregatori
- **Strumenti online generativi / casuali da studiare**: Pendolo, Spectroscanner, Tone Circle, Arpeggi, Kandinsky (Chrome Music Lab), Patatap, Music Genie.

### Risorse Audio & Musicali Gratuite
- **Database / Community**: Patchstorage, Freesound, ccMixter, BitMidi, Looperman, Cymatics, LANDR Samples, Producer Spot, Chord Progressions (GitHub).
- **Canali YouTube**: David Hilowitz Music.
- **Studio di Design & Performers**: Plan8, Active Theory; Clayton Knight, Moldover, Laetitia Sonami, Collezione di Google; Vintage Sequential Circuits Ads (poster).
- **Siti strumenti giocattolo**: Argos, Early Learning Centre, Gametrack.

---

## 9. Ricerca NIME, HCI & Bibliografia

### Temi Principali Annotati
- **Campo di ricerca**: Human-Computer Interaction (HCI), Tangible User Interface (TUI), New Interfaces for Musical Expression (NIME), Modern instruments for DJs, Create Interactive Electronic Instruments.
- **Electronic Body Music (4:3)** & **Pubblico / Audience Interaction** (es. *Turntable-Based Electronic Music and Embodied Audience Interaction*).

### NIME — Augmentazione della Chitarra (41 Paper di Riferimento)
1. An Approach to Instrument Augmentation: the Electric Guitar
2. Guitar augmentation for Percussive Fingerstyle
3. Visual Methods for the Retrieval of Guitarist Fingering
4. A Mobile Wireless Augmented Guitar
5. Muscle-Guided Guitar Pedalboard
6. Dextoria - An embedded system to control electric guitar effects via sound-producing gestures
7. Bela-Based Augmented Acoustic Guitars for Sonic Microinteraction
8. Guitar Machine: Robotic Fretting Augmentation for Hybrid Human-Machine Guitar Play
9. Augmenting a Guitar with its Digital Footprint
10. Robotically Augmented Electric Guitar for Shared Control
11. A Gesture Detection with Guitar Pickup and Earphones
12. The Talking Guitar: Headstock Tracking and Mapping Strategies
13. Voice-controlled plucked bass guitar through two synthesis techniques
14. The Actuated guitar: Implementation and user test on children with Hemiplegia
15. Haptic-Listening and the Classical Guitar
16. Mechanisms for Controlling Complex Sound Sources: Applications to Guitar Feedback Control
17. Multimodal Guitar: A Toolbox For Augmented Guitar Performances
18. Left and right-hand guitar playing techniques detection
19. The MIDI Pick: Trigger Serial Data, Samples, and MIDI from a Guitar Pick
20. Considering Virtual & Physical Aspects in Acoustic Guitar Design
21. A Component-Based Approach for Modeling Plucked-Guitar Excitation Signals
22. A Left Hand Gesture Caption System for Guitar Based on Capacitive Sensors
23. SEPTAR: Audio Breakout Design for Multichannel Guitar
24. An Adapted Bass Guitar for One-Handed Playing
25. Mountain Guitar: a Musical Instrument for Everyone
26. LEMUR GuitarBot: MIDI Robotic String Instrument
27. 'GXtar', an Interface Using Guitar Techniques
28. Construction of a System for Recognizing Touch of Strings for Guitar
29. A corpus-based method for controlling guitar feedback
30. A Longitudinal Field Trial with a Hemiplegic Guitarist Using The Actuated Guitar
31. YouHero: Making an Expressive Concert Instrument from the GuitarHero Controller
32. Designing and Building Expressive Robotic Guitars
33. The Midi-AirGuitar, A serious Musical Controller with a Funny Name
34. Slide Guitar Synthesizer with Gestural Control
35. The Electrobass
36. The Electrosteel
37. DIGITL: A Reduction of Guitar
38. StrumBot --- An Overview of a Strumming Guitar Robot
39. Percussive Fingerstyle Guitar through the Lens of NIME: an Interview Study
40. GuitarAMI and GuiaRT
41. When is a Guitar not a Guitar? Cultural Form, Input Modality and Expertise

---

### Bibliografia Tematica & Accademica Completa

#### Interazione, Storia del Pulsante & Design Emotivo
- Bill DeRouchey, *History of the Button* / *The Evolution of Button Design*
- Collins, K. (2013). *Playing with Sound: A Theory of Interacting with Sound and Music in Video Games*. The MIT Press.
- Mainsbridge, M. (2022). *Body as Instrument: Performing with Gestural Systems in Live Electronic Music*. Bloomsbury Academic.
- Diagram Group. (1976). *Musical Instruments of the World: An Illustrated Encyclopedia*. Paddington Press.
- Oriolo, A. (2012). *Storia ed evoluzione degli strumenti musicali elettronici*. Tesi di laurea, Università degli Studi di Milano.
- Hassenzahl, M. (2010). *Experience Design: Technology for All the Right Reasons*. Morgan & Claypool Publishers.
- Norman, D. A. (2004). *Emotional Design: Why We Love (or Hate) Everyday Things*. Basic Books.
- Picard, R. W. (1997). *Affective Computing*. MIT Press.
- Spano, V. (2022). *Il simbolismo degli strumenti musicali*. Tesi di laurea in Musicoterapia.

#### Riferimenti Accademici (1–162)
1. Adorno, T. W. (1959). *Filosofia della musica moderna*. (G. Manzoni, Trad.). Giulio Einaudi editore.
2. Andersen, K., & Gibson, D. (2017). The Instrument as the Source of New in New Music. *Design Issues*, 33(3), 37–55.
3. Ansdell, G. (2014). *How music helps: In music therapy and everyday life*. Ashgate Publishing.
4. Ansdell, G., & DeNora, T. (2012). Musical flourishing: community music therapy, controversy, and the cultivation of wellbeing. In *Music, health and wellbeing* (pp. 97–112). Oxford University Press.
5. Armitage, J. (2022). *Subtlety and detail in digital musical instrument design* [Tesi di Dottorato]. Queen Mary University of London.
6. Armitage, J., & McPherson, A. (2018). Crafting Digital Musical Instruments: An Exploratory Workshop Study. *Proc. NIME*.
7. Armitage, J., Morreale, F., & McPherson, A. (2017). The Finer the Musician, the Smaller the Details: NIMEcraft under the Microscope. *Proc. NIME* (pp. 393–398).
8. Aylward, R., & Paradiso, J. A. (2006). Sensemble: A wireless, compact, multi-user sensor system for interactive dance. *Proc. NIME* (pp. 134–139).
9. Baalman, M. A. J. (2017). Interplay between Composition, Instrument Design and Performance. In *Musical Instruments in the 21st Century* (pp. 225–241). Springer.
10. Baker, F. A. (2013). Therapeutic songwriting. In *International dictionary of music therapy* (p. 31). Routledge.
11. Baker, F. A., & MacDonald, R. A. R. (2013). Flow, identity, achievement, satisfaction and ownership during therapeutic songwriting experiences. *Musicae Scientiae*, 17, 129–144.
12. Barbosa, J., Calegario, F., Teichrieb, V., Ramalho, G., & McGlynn, P. (2012). Considering Audience's View Towards an Evaluation Methodology for Digital Musical Instruments. *Proc. NIME*.
13. Barbosa, J., Malloch, J., Wanderley, M., & Huot, S. (2015). What does "Evaluation" mean for the NIME community? *Proc. NIME* (pp. 156–161).
14. Barrett, M. S. (2011). Musical narratives: A study of a young child's identity work in and through music-making. *Psychology of Music*, 39(4), 403–423.
15. Bates, E. (2012). The Social Life of Musical Instruments. *Ethnomusicology*, 56(3), 363–395.
16. Becker, H. S. (2000). The etiquette of improvisation. *Mind, Culture, and Activity*, 7(3), 171–176.
17. Benford, S., McGarry, G., Hazzard, A., Chamberlain, A., Gibson, R., & Avila, J. P. M. (2023). Augmenting musical instruments with digital identities. *Journal of New Music Research*, 52(5), 436–455.
18. Berthaut, F., Marshall, M. T., Subramanian, S., & Hachet, M. (2013). Rouages: Revealing the Mechanisms of Digital Musical Instruments to the Audience. *Proc. NIME*.
19. Bevilacqua, F., Guédy, F., Schnell, N., Fléty, E., & Leroy, N. (2007). Wireless Sensor Interface and Gesture-Follower for Music Pedagogy. *Proc. NIME* (pp. 124–129).
20. Bin, S. A., Bryan-Kinns, N., & McPherson, A. P. (2016). Skip the Pre-Concert Demo: How Technical Familiarity and Musical Style Affect Audience Response. *Proc. NIME*.
21. Blaine, T., & Fels, S. (2003). Contexts of Collaborative Musical Experiences. *Proc. NIME* (pp. 129–134).
22. Bongers, B. (2000). Physical interfaces in the electronic arts. In *Trends in Gestural Control of Music*. IRCAM—Centre Pompidou.
23. Bown, O., Eldridge, A., & McCormack, J. (2009). Understanding Interaction in Contemporary Digital Music: from instruments to behavioural objects. *Organised Sound*, 14(2), 188–196.
24. Brewster, B., & Broughton, F. (2010). *The Record Players: DJ Revolutionaries*. DJhistory.com.
25. Bruscia, K. E. (1998). *Defining music therapy* (2nd ed.). Barcelona Publishers.
26. Cadoz, C., & Wanderley, M. M. (2000). Gesture-Music. In *Trends in Gestural Control of Music* (pp. 71–94). IRCAM.
27. Calegario, F., Tragtenberg, J., Frisson, C., Meneses, E., Malloch, J., Cusson, V., & Wanderley, M. M. (2021). Documentation and Replicability in the NIME Community. *Proc. NIME*.
28. Cance, C., Genevois, H., & Dubois, D. (2013). What is instrumentality in new digital devices? A contribution from cognitive linguistics & psychology. In *La musique et ses instruments* (pp. 283–298). Delatour France.
29. Capra, O., Berthaut, F., & Grisoni, L. (2020). All You Need Is LOD: Levels of Detail in Visual Augmentations for the Audience. *Proc. NIME*.
30. Carfoot, G. (2006). Acoustic, electric and virtual noise: The cultural identity of the guitar. *Leonardo Music Journal*, 16, 35–39.
31. Chadabe, J. (1997). *Electric sound: The past and promise of electronic music*. Prentice Hall.
32. Chamberlain, A., & Kallionpää, M. (2015). The Carolan Guitar: A Thing That Tells Stories. *Proc. NIME*.
33. Clarke, E. F. (2005). *Ways of listening: An ecological approach to the perception of musical meaning*. Oxford University Press.
34. Collins, K. (2013). *Playing with sound: A theory of interacting with sound and music in video games*. The MIT Press.
35. Collins, N. (2020). *Handmade electronic music: The art of hardware hacking* (3rd ed.). Routledge.
36. Collins, N., McLean, A., Rohrhuber, J., & Ward, A. (2003). Live coding in laptop performance. *Organised Sound*, 8(3), 321–330.
37. Cone, E. T. (1974). *The composer's voice*. University of California Press.
38. Cook, P. R. (2001). Principles for Designing Computer Music Controllers. *Proc. NIME* (pp. 3–6).
39. Correia, N. N., Castro, D., & Tanaka, A. (2017). The Role of Live Visuals in Audience Understanding of Electronic Music Performances. *Proc. Audio Mostly*.
40. Creech, A., Hallam, S., McQueen, H., & Varvarigou, M. (2013). The power of music in the lives of older adults. *Research Studies in Music Education*, 35(1), 87–102.
41. Davidson, J. W. (2002). The solo performer's identity. In *Musical identities* (pp. 97–113). Oxford University Press.
42. DeNora, T. (2000). *Music in everyday life*. Cambridge University Press.
43. Dobrian, C., & Koppelman, D. (2006). The 'E' in NIME: Musical Expression with New Computer Interfaces. *Proc. NIME*.
44. dos Santos Silva, C., Araújo, M. V., & Marinho, H. (2024). Attitudes in music practice: a survey exploring the self-regulated learning processes of advanced Brazilian and Portuguese musicians. *Frontiers in Psychology*, 15, 1324100.
45. Dourish, P. (2004). *Where the action is: The foundations of embodied interaction*. MIT Press.
46. Elliott, D. J., & Silverman, M. (2015). *Music matters: A philosophy of music education* (2nd ed.). Oxford University Press.
47. Emerson, G., & Egermann, H. (2020). Exploring the motivations for building new digital musical instruments. *Musicae Scientiae*, 24(3), 313–329.
48. Enders, B. (2017). From Idiophone to Touchpad. The Technological Development to the Virtual Musical Instrument. In *Musical Instruments in the 21st Century* (pp. 45–58). Springer.
49. Ericsson, K. A., Krampe, R. T., & Tesch-Römer, C. (1993). The role of deliberate practice in the acquisition of expert performance. *Psychological Review*, 100(3), 363–406.
50. Fasciani, S. (2024). Bibliometric Analysis of NIME References and Citations. *Proc. NIME*.
51. Fasciani, S., & Goode, J. (2021). 20 NIMEs: Twenty Years of New Interfaces for Musical Expression. *Proc. NIME*.
52. Fels, S., & Lyons, M. J. (2011). Interaction and Music Technology. *INTERACT 2011*, Part IV, LNCS 6949 (pp. 691–692).
53. Fiebrink, R. (2017). Machine Learning as Meta-Instrument: Human-Machine Partnerships Shaping Expressive Instrumental Creation. In *Musical Instruments in the 21st Century* (pp. 137–151). Springer.
54. Fiebrink, R., Wang, G., & Cook, P. R. (2007). Don't forget the laptop: using native input capabilities for expressive musical control. *Proc. NIME*.
55. Fiske, J. (1987). Intertextuality. In *Television culture* (pp. 108–127). Methuen.
56. Folkestad, G. (2002). National identity and music. In *Musical identities* (pp. 151–162). Oxford University Press.
57. Frid, E. (2019). Accessible Digital Musical Instruments—A Review of Musical Interfaces in Inclusive Music Practice. *Multimodal Technologies and Interaction*, 3(3), 57.
58. Gabrielsson, A. (2011). *Strong experiences with music*. Oxford University Press.
59. Gaye, L., Holmquist, L. E., Behrendt, F., & Tanaka, A. (2006). Mobile music technology: Report on an emerging community. *Proc. NIME* (pp. 22–25).
60. Gimenes, M., Largeron, P.-E., & Miranda, E. (2016). Frontiers: Expanding Musical Imagination With Audience Participation. *Proc. NIME*.
61. Green, L. (2008). *Music, informal learning and the school: a new classroom pedagogy*. Ashgate.
62. Gurevich, M., & Treviño, J. (2007). Expression and Its Discontents: Toward an Ecology of Musical Creation. *Proc. NIME* (pp. 106–111).
63. Hargreaves, D. J., MacDonald, R., & Miell, D. (2012). Musical identities mediate musical development. In *The Oxford Handbook of Music Education* (pp. 125–142). Oxford University Press.
64. Harrison, J., Jack, R. H., Morreale, F., & McPherson, A. P. (2018). When is a guitar not a guitar? cultural form, input modality and expertise. *Proc. NIME* (pp. 299–304).
65. Hindle, A. (2013). SWARMED: Captive Portals, Mobile Devices, and Audience Participation in Multi-User Music Performance. *Proc. NIME*.
66. Holmes, T. (2008). *Electronic and experimental music: Technology, music, and culture* (3rd ed.). Routledge.
67. Hopkins, T. (2024). SwimTunes: A Game-based Audience Participation System for Swimming Pools. *Proc. NIME*.
68. How, E. R., Tan, L., & Miksza, P. (2022). A PRISMA review of research on music practice. *Musicæ Scientiae*, 26, 675–697.
69. Hunt, A., Wanderley, M. M., & Paradis, M. (2002). The importance of parameter mapping in electronic instrument design. *Proc. NIME* (pp. 149–154).
70. Jack, R. H., Harrison, J., & McPherson, A. (2020). Digital Musical Instruments as Research Products. *Proc. NIME*.
71. Jenkins, H. (1992). *Textual poachers: Television fans and participatory culture*. Routledge.
72. Jensenius, A. R. (2014). To gesture or Not? An Analysis of Terminology in NIME Proceedings 2001–2013. *Proc. NIME* (pp. 217–220).
73. Jensenius, A. R., & Lyons, M. J. (Eds.). (2017). *A NIME reader: Fifteen years of new interfaces for musical expression*. Springer.
74. Jordà, S. (2005). *Digital Lutherie: Crafting Musical Computers for New Musics' Performance and Improvisation* [Tesi di Dottorato]. Universitat Pompeu Fabra, Barcelona.
75. Juslin, P. N., & Laukka, P. (2004). Expression, perception, and induction of musical emotions: A review and a questionnaire study of everyday listening. *Journal of New Music Research*, 33, 217–238.
76. Katz, M. (2010). *Capturing sound: How technology has changed music* (2nd ed.). University of California Press.
77. Kimenai, F., & Winter, C. (2024). *Music Moves Europe: Study on the European Music Ecosystem*. European Commission.
78. Knapp, R. B., & Lusted, H. S. (1990). A bioelectric controller for computer music applications. *Computer Music Journal*, 14(1), 42–47.
79. Lamont, A. (2002). Musical identities and the school environment. In *Musical identities* (pp. 41–59). Oxford University Press.
80. Larsen, J. V., Overholt, D., & Moeslund, T. B. (2014). The Actuated Guitar: Implementation and User Test on Children with Hemiplegia. *Proc. NIME*.
81. Lee, S. W., & Freeman, J. (2019). Live Writing: Real-time Projection of a Performer's Writing as an Audiovisual Performance. *Proc. NIME*.
82. Leman, M. (2008). *Embodied music cognition and mediation technology*. MIT Press.
83. Lionetti, D., Belluco, P., Zanoni, M., & Turchet, L. (2024). Muscle-Guided Guitar Pedalboard: Exploring Interaction Strategies Through Surface Electromyography and Deep Learning. *Proc. NIME*.
84. MacDonald, R. A. R., Hargreaves, D. J., & Miell, D. E. (Eds.). (2002). *Musical identities*. Oxford University Press.
85. MacDonald, R. A. R., Hargreaves, D. J., & Miell, D. (Eds.). (2017). *Handbook of musical identities*. Oxford University Press.
86. Mainsbridge, M. (2022). *Body as instrument: Performing with gestural systems in live electronic music*. Bloomsbury Academic.
87. Marquez-Borbon, A., & Stapleton, P. (2015). Fourteen Years of NIME: The Value and Meaning of 'Community' in Interactive Music Research. *Proc. NIME* (pp. 307–312).
88. Masu, R., Merendino, N., Rodà, A., & Turchet, L. (2024). Sustainable Internet of Musical Things: Strategies to Account for Environmental and Social Sustainability in Network-Based Interactive Music Systems. *IEEE Access*, 12, 62818–62833.
89. McPherson, A., Morreale, F., & Harrison, J. (2019). Musical Instruments for Novices: Comparing NIME, HCI and Crowdfunding Approaches. In *New Directions in Music and Human-Computer Interaction* (pp. 179–212). Springer.
90. Merendino, N. (2024). *Toward Sustainable Practices in Networked Musical Devices: Theoretical and Practical Insights* [Tesi di Dottorato]. University of Padova.
91. Merendino, N., Lepri, G., Rodà, A., & Masu, R. (2023). Redesigning the Chowndolo: A Reflection-on-Action Analysis to Identify Sustainable Strategies for NIMEs Design. *Proc. NIME*.
92. Miksza, P. (2012). The development of a measure of self-regulated practice behavior for beginning and intermediate instrumental music students. *Journal of Research in Music Education*, 59, 321–338.
93. Miller, K. (2012). *Playing along: Digital games, YouTube, and virtual performance*. Oxford University Press.
94. Miranda, E. R., & Wanderley, M. M. (2006). *New digital musical instruments: Control and interaction beyond the keyboard*. A-R Editions.
95. Moore, F. R. (1988). The dysfunctions of MIDI. *Computer Music Journal*, 12(1), 19–28.
96. Morreale, F., & McPherson, A. (2017). Design for Longevity: Ongoing Use of Instruments from NIME 2010-14. *Proc. NIME* (pp. 192–197).
97. Naphtali, D. (2017). What If Your Instrument Is Invisible? In *Musical Instruments in the 21st Century* (pp. 397–412). Springer.
98. Norman, D. A. (2004). *Emotional design: Why we love (or hate) everyday things*. Basic Books.
99. O'Modhrain, S. (2011). A framework for the evaluation of digital musical instruments. *Computer Music Journal*, 35(1), 28–42.
100. Oliveros, P. (1984). *Software for people: Collected writings 1963-80*. Smith Publications.
101. Palacio-Quintin, C. (2008). Eight Years of Practice on the Hyper-Flute: Technological and Musical Perspectives. *Proc. NIME* (pp. 293–298).
102. Paradiso, J. A. (1999). The brain opera technology: New instruments and gestural sensors for musical interaction and performance. *Journal of New Music Research*, 28(2), 130–149.
103. Perone, J. E. (2022). *Music and technology: A historical encyclopedia*. Greenwood.
104. Perreault, D., Drouin-Trempe, V., Cusson, V., Drouin, D., & Audry, S. (2025). From Performance to Installation: How Interactive Reinforcement Learning Reframes the Roles of Performers and Audiences. *Proc. NIME '25*.
105. Peters, D. (2017). Instrumentality as Distributed, Interpersonal, and Self-Agential: Aesthetic Implications of an Instrumental Assemblage and Its Fortuitous Voice. In *Musical Instruments in the 21st Century* (pp. 67–78). Springer.
106. Pinch, T., & Trocco, F. (2002). *Analog days: The invention and impact of the Moog synthesizer*. Harvard University Press.
107. Poupyrev, I., Lyons, M. J., Fels, S., & Blaine, T. (2001). New Interfaces for Musical Expression. *Proc. CHI 2001 Extended Abstracts* (pp. 491–492). ACM.
108. Pressing, J. (1990). Cybernetic issues in interactive performance systems. *Computer Music Journal*, 14(1), 12–25.
109. Radicioni, D., Anselma, L., & Lombardo, V. (2004). A segmentation-based prototype to compute string instruments fingering. *Proc. Conference on Interdisciplinary Musicology*.
110. Reimer, P. J. C., & Wanderley, M. M. (2021). Embracing Less Common Evaluation Strategies for Studying User Experience in NIME. *Proc. NIME*.
111. Rentfrow, P. J., & Gosling, S. D. (2003). The do re mi's of everyday life: The structure and personality correlates of music preferences. *Journal of Personality and Social Psychology*, 84, 1236–1256.
112. Reynolds, S. (2012). *Energy flash: A journey through rave music and dance culture*. Soft Skull Press.
113. Rodgers, T. (2010). *Pink noises: Women on electronic music and sound*. Duke University Press.
114. Rodger, M., Stapleton, P., van Walstijn, M., Ortiz, M., & Pardue, L. (2020). What makes a good musical instrument? A matter of processes, ecologies and specificities. *Proc. NIME* (pp. 405–410).
115. Rognoni, L. (1959). La musicologia filosofica di Adorno. In T. W. Adorno, *Filosofia della musica moderna* (pp. IX–XXXIV). Giulio Einaudi editore.
116. Rowe, R. (1993). *Interactive music systems: Machine listening and composing*. MIT Press.
117. Salter, C. (2010). *Entangled: Technology and the transformation of performance*. MIT Press.
118. Samuels, K. (2015). The Meanings in Making: Openness, Technology and Inclusive Music Practices for People with Disabilities. *Leonardo Music Journal*, 25, 25–29.
119. Schaeffer, P. (1966). *Traité des objets musicaux*. Seuil.
120. Schloss, W. A. (2003). Using contemporary technology in live performance: The dilemma of the performer. *Journal of New Music Research*, 32(3), 239–242.
121. Schnell, N., & Battier, M. (2002). Introducing composed instruments, technical and musicological implications. *Proc. NIME*.
122. Schön, D. A. (1983). *The reflective practitioner: How professionals think in action*. Basic Books.
123. Schubert, E. (2012). Spreading activation and dissociation: a cognitive mechanism for creative processing in music. In *Musical imaginations* (pp. 124–140). Oxford University Press.
124. Serafin, S., & Young, D. (2003). Bowed string physical model validation through use of a bow controller and examination of bow strokes. *Proc. Stockholm Musical Acoustics Meeting*.
125. Shapiro, P. (Ed.). (2000). *Modulations: A history of electronic music*. Caipirinha Productions.
126. Simondon, G. (1958). *Du mode d'existence des objets techniques*. Aubier.
127. Sinyor, E. (2006). *Digital Musical Instruments: A Design Approach Based on Moving Mechanical Systems* [Tesi di Master]. McGill University.
128. Sloboda, J. A. (1992). Empirical studies of emotional response to music. In *Cognitive bases of musical communication*. APA.
129. Small, C. (1998). *Musicking: The meanings of performing and listening*. Wesleyan University Press.
130. Snyder, J. (2017). The Birl: Adventures in the Development of an Electronic Wind Instrument. In *Musical Instruments in the 21st Century* (pp. 181–205). Springer.
131. Sonami, L. (2016). Lecture on machine learning. In *Machine Learning for Musicians and Artists*. Kadenze, Inc.
132. Stowell, D., Plumbley, M. D., & Bryan-Kinns, N. (2008). Discourse analysis evaluation method for expressive musical interfaces. *Proc. NIME08*.
133. Sullivan, J. D. (2021). *Built for Performance: Designing Digital Musical Instruments for Professional Use* [Tesi di Dottorato]. McGill University.
134. Tahiroğlu, K. (2024). Musical intra-actions with digital musical instruments. *Journal of New Music Research*.
135. Tammen, H. (2017). Case Study: The Endangered Guitar. In *Musical Instruments in the 21st Century* (pp. 207–221). Springer.
136. Tanaka, A. (2000). Musical Performance Practice on Sensor-Based Instruments. In *Trends in Gestural Control of Music* (pp. 389–405). IRCAM.
137. Taruskin, R. (1995). *Text and Act*. Oxford University Press.
138. Théberge, P. (1997). *Any sound you can imagine: Making music/consuming technology*. Wesleyan University Press.
139. Torre, G., & Andersen, K. (2017). Instrumentality, Time and Perseverance. In *Musical Instruments in the 21st Century* (pp. 127–136). Springer.
140. Trevarthen, C. (2002). Origins of identity: Evidence from infancy for musical social awareness. In *Musical identities* (pp. 21–38). Oxford University Press.
141. Trueman, D., & Cook, P. R. (1999). Bossa: The deconstructed violin reconstructed. *Proc. ICMC* (pp. 232–239).
142. Turchet, L., & Barthet, M. (2018). Demo of Interactions Between a Performer Playing a Smart Mandolin and Audience Members using Musical Haptic Wearables. *Proc. NIME*.
143. Turchet, L., Fischione, C., Essl, G., Keller, D., & Barthet, M. (2018). Internet of musical things: Vision and challenges. *IEEE Access*, 6, 61994–62017.
144. UNCTAD. (2024). *Creative Economy Outlook 2024*. United Nations.
145. Varela, F. J., Thompson, E., & Rosch, E. (1992). *The embodied mind: Cognitive science and human experience*. MIT Press.
146. Waisvisz, M. (1985). The Hands, a set of remote MIDI-controllers. *Proc. ICMC* (pp. 313–318).
147. Wanderley, M. M. (2002). Quantitative Analysis of Non-obvious Performer Gestures. In *Gesture and Sign Language in Human-Computer Interaction* (pp. 241–253). Springer-Verlag.
148. Wanderley, M. M., & Battier, M. (Eds.). (2000). *Trends in gestural control of music*. IRCAM.
149. Wanderley, M. M., & Orio, N. (2002). Evaluation of input devices for musical expression: Borrowing tools from HCI. *Computer Music Journal*, 26(3), 62–76.
150. Wang, G., & Cook, P. R. (2004). On-the-fly programming: using code as an expressive musical instrument. *Proc. NIME* (pp. 138–143).
151. Ward, A., Rohrhuber, J., Olofsson, F., McLean, A., Griffiths, D., Collins, N., & Alexander, A. (2004). Live algorithm programming and a temporary organisation for its promotion. *Proc. README Software Art Conference*.
152. Waters, S. (2007). Performance Ecosystems: Ecological Approaches to Musical Interaction. *Proc. EMS07*.
153. Weitzner, N., Freeman, J., Garrett, S., & Chen, Y.-L. (2012). massMobile - an Audience Participation Framework. *Proc. NIME*.
154. Wessel, D., & Wright, M. (2002). Problems and prospects for intimate musical control of computers. *Computer Music Journal*, 26(3), 11–22.
155. Wu, J. C., Weitzner, N., Yeh, Y., Abel, J., Michon, R., & Wright, M. (2016). The Tibetan Singing Prayer Wheel: A Hybrid Musical-Spiritual Instrument using Gestural Control. *Journal of New Music Research*, 45(1), 58–78.
156. Xambó, A. (2018). Who Are the Women Authors in NIME?–Improving Gender Balance in NIME Research. *Proc. NIME* (pp. 174–177).
157. Xambó, A., & Roma, G. (2020). Performing Audiences: Composition Strategies for Network Music using Mobile Phones. *Proc. NIME* (pp. 55–60).
158. Young, D. (2002). The Hyperbow: A precision violin interface. *Proc. ICMC* (pp. 489–492).
159. Z, Pamela. (2003). A Tool Is a Tool. In *Women, Art, and Technology* (pp. 348–361). MIT Press.
160. Zbyszyński, M., Wright, M., Momeni, A., & Cullen, D. (2007). Ten years of tablet musical interfaces at CNMAT. *Proc. NIME*.
161. Zimmerman, B. J. (2000). Attaining self-regulation: A social cognitive perspective. In *Handbook of self-regulation* (pp. 13–39). Academic Press.
162. Zimmerman, J., & Forlizzi, J. (2014). Research through design. In *Ways of Knowing in HCI* (pp. 167–189). Springer.
