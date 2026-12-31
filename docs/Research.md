# Research plan: FDG 2027

Related work, candidate research questions, and a recommended paper that fits
the deadline. Written 2026-12-30.

**Recommendation in one paragraph.** Write a *Generative AI and Games* paper on
what happens to a language model's design intent on its way through a game
engine. Vary how the model expresses a region (character grid, primitive edits,
composite tools), and record for every delivered tile whether it came from the
model, a tool, a placement rule or a repair. This needs no gameplay, no player
study and no story system. It fits the conference theme, and it is a question
the closest recent papers don't appear to answer.

## 1. Deadlines and format

From the [call for papers](http://fdg2027.org/authorinformation.html) and
[guidelines](http://fdg2027.org/submissionguidelines.html), read 2026-12-30.
All deadlines are 23:59 AoE.

| What | Date |
|---|---|
| Full paper: title, authors, tracks **and abstract** | **2027-01-11** (was 01-04) |
| Full paper: PDF | **2027-01-18** (was 01-11) |
| Late-breaking work (6 pages), games and demos (4 pages + video) | 2027-03-08 |

* The tables on both pages show the earlier dates struck out, but the running
  text of the call still says January 4 and 11. **Confirm with the chairs, or
  submit the metadata by January 4 to be safe.** `MVP_PLAN.md` and
  `GENERATION_PLAN.md` still list the earlier dates.
* About 16 pages, single column, excluding references; over 24 is desk-rejected.
* The author list can't change between metadata and full submission.
* LLM work belongs in **Generative AI and Games**; the Game AI track says it is
  not intended for LLM-based research.
* Review is double-anonymous. This repository is public and names FDG 2027, so
  use an anonymised copy for supplementary material.

## 2. Related work

How far each source was checked: **[R]** read in part or full, **[A]** abstract
or project page only, **[M]** bibliographic record confirmed, description from
general knowledge. **Read [A] and [M] items before citing them for a claim.**

### 2.1 Mixed-initiative design and expressive range

| Work | Why it matters here |
|---|---|
| Smith, Whitehead, Mateas. *Tanagra: A Mixed-Initiative Level Design Tool.* FDG 2010 [M]; journal version, IEEE TCIAIG 2011 [M] | A person and a solver share authorship while constraints keep the level playable. Our setting replaces the person with a model and asks what the constraints do to its intent. |
| Smith, Whitehead. *Analyzing the Expressive Range of a Level Generator.* PCG Workshop 2010 [M] | The evaluation method we would extend: compare the space of outputs, not single examples. |
| Smith et al. *Launchpad.* IEEE TCIAIG 2011 [M] | Generation organised around player action rather than geometry. |
| Smith, Othenin-Girard, Whitehead, Wardrip-Fruin. *PCG-Based Game Design: Creating Endless Web.* FDG 2012 [A] | The player's actions determine how the world is created. The closest ancestor of this project's long-term loop. |
| Smith. *Understanding Procedural Content Generation.* CHI 2014 [M] | A design-centred account of the roles PCG plays in games. |
| Liapis, Yannakakis, Togelius. *Designer Modeling for Sentient Sketchbook.* CIG 2014 [M] | Models the designer's intent from their edits. |
| Alvarez et al. *Interactive Constrained MAP-Elites* for dungeon design. CoG 2019 [M] | Designer edits and quality-diversity search in dungeon rooms. |
| Guzdial et al. *Friend, Collaborator, Student, Manager.* CHI 2019 [M] | How designers relate to an AI level-design partner. |
| Cook, Gow, Smith, Colton. *Danesh.* IEEE ToG 2022 [M] | Tools for understanding a generator's behaviour. |

### 2.2 Dungeon and level generation

| Work | Why it matters here |
|---|---|
| Dormans. *Adventures in Level Design.* PCG Workshop 2010 [A]; Dormans, Bakkes, IEEE TCIAIG 2011 [M] | Generates **missions and spaces as separate structures**. Bears directly on option F in `STRUCTURE_GENERATION.md` and on linking story state to regions. |
| van der Linden, Lopes, Bidarra. *Procedural Generation of Dungeons.* IEEE TCIAIG 2014 [M] | Survey; the standard starting reference. |
| Togelius et al. *Search-Based PCG.* IEEE TCIAIG 2011 [M]; Summerville et al. *PCGML.* IEEE ToG 2018 [M] | The two reference surveys of the field's methods. |
| Smith, Mateas. *Answer Set Programming for PCG.* IEEE TCIAIG 2011 [M] | Declares the design space and lets a solver fill it. Relevant to the planned relation solver. |
| Horswill, Foged. *Fast Procedural Level Population with Playability Constraints.* AIIDE 2012 [M] | Placing objects under playability constraints, as `dress` and `connect` do. |
| Karth, Smith. *WaveFunctionCollapse Is Constraint Solving in the Wild.* FDG 2017 [M] | Local adjacency constraints as a generator. |
| Khalifa et al. *PCGRL.* AIIDE 2020 [M] | Level generation as a sequence of edits. |
| Zhang et al. *Video Game Level Repair via Mixed Integer Linear Programming.* AIIDE 2020 [A] | Repairs levels with as few edits as possible. **The key precedent for measuring what repair changes.** |
| Bazzaz, Cooper. *Level Generation with Constrained Expressive Range.* FDG 2025 [A] | Targets cells of the expressive range directly. |
| Withington, Tokarchuk. *The Right Variety.* FDG 2023 [M] | How to choose expressive-range metrics. |
| Mariño, Reis, Lelis. AIIDE 2015 [M]; Summerville. *Expanding Expressive Range.* AIIDE 2018 [M] | Evaluating the evaluation metrics themselves. |
| Endrovski, Dormans, Bidarra. *What Game Developers Actually Want from Procedural Level Generation Tools.* FDG 2026 [A] | Survey of 120 professionals: they put creative control and transparency ahead of automation. **Strong motivation for tracing who did what.** |

### 2.3 Mechanics, logics and play traces

| Work | Why it matters here |
|---|---|
| Dormans. *Simulating Mechanics to Study Emergence in Games.* AIIDE 2011 [M] | The Machinations line of work. It models resource flow rather than space, so it suits the ecology and later interactions more than this paper. |
| Wardrip-Fruin, Mateas. *Defining Operational Logics.* DiGRA 2009 [A]; Osborn, Wardrip-Fruin, Mateas. *Refining Operational Logics.* FDG 2017 [A] | Vocabulary for how system operations carry meaning. |
| Osborn et al. *Playspecs: Regular Expressions for Game Play Traces.* AIIDE 2015 [A] | A ready-made formalism for narrative conditions over the action log (`MVP_PLAN.md`, tasks 2 and 4). |
| Osborn et al. *Is Your Game Generator Working? Evaluating Gemini, an Intentional Generator.* AIIDE 2019 [M] | Evaluates a generator against stated intent. **Read closely; nearest in spirit to our intent measure.** |

### 2.4 Player modelling and interactive narrative

| Work | Why it matters here |
|---|---|
| Thue, Bulitko, Spetch, Wasylishen. *Interactive Storytelling: A Player Modelling Approach* (PaSSAGE). AIIDE 2007 [A] | Learns a player's style and picks story events to suit it. The natural comparison for the full system. |
| Thue, Bulitko, Spetch, Romanuik. *Player Agency and the Relevance of Decisions.* ICIDS 2010 [M] | Perceived agency, which the full system must measure. |
| Riedl, Bulitko. *Interactive Narrative: An Intelligent Systems Approach.* AI Magazine 2013 [M] | Survey of experience management. |
| Hartsook, Zook, Das, Riedl. *Toward Supporting Stories with Procedurally Generated Game Worlds.* CIG 2011 [M] | Builds a world to fit a story. |
| Balint, Bidarra. *Procedural Generation of Narrative Worlds.* IEEE ToG 2023 [M] | Recent work on the same problem. |
| Sandhu, McCoy. *Exploring the Union Between Procedural Narrative and PCG.* ICIDS 2023 [M] | Positions the two fields against each other. |
| Davern, Haahr. *Procedural Generation of Narrative Puzzles for Open World Games.* ICIDS 2023 [M] | Narrative constraints realised in space. |
| Alvarez, Font. *TropeTwist.* FDG 2022 [M]; Alvarez, Font, Togelius. *Story Designer.* FDG 2022 [M] | Narrative structure as an editable, generated object. |
| Barros, Liapis, Togelius. *Playing with Data.* DiGRA/FDG 2016 [M] | Adventures generated from open data. |

### 2.5 Critical perspectives

| Work | Why it matters here |
|---|---|
| Karth. *Preliminary Poetics of Procedural Generation in Games.* DiGRA 2018 [A]; ToDiGRA 2019 [M] | Vocabulary for how generation affects players. |
| Dawson. *"Planting World Seeds".* DiGRA 2025 [A] | Argues that generation can hide production labour. Supports the "blame" framing. |
| Betts. *Pattern Recognition: Gameplay as Negotiating Procedural Form.* DiGRA 2011 [M] | Uses the theme's own term, negotiation. |

### 2.6 Language models that generate levels: the closest work

| Work | What it does | What it leaves open for us |
|---|---|---|
| Todd et al. *Level Generation Through LLMs.* FDG 2023 [M]; Sudhakaran et al. *MarioGPT.* NeurIPS 2023 [A] | Models write tiles directly | No engine-side tools or repair |
| Nasir, Togelius. *Practical PCG Through LLMs.* CoG 2023 [M]; Nasir, James, Togelius. *Word2World.* arXiv 2024 [A] | Playable games built from stories | Not a comparison of interfaces |
| Whitehead et al. *Conversational Interactions with Procedural Generators Using LLMs.* FDG 2025 [R] | Prototypes of tool use and direct manipulation; found direct manipulation "disappointing" and chose not to report it further | **States the control/expressivity trade-off but doesn't measure it** |
| Jiang, Earle, Khalifa, Togelius. *Agentic PCG.* SSRN 2026 [A] | An agent edits levels with tile edits and PCG algorithms | No tool comparison on the project page |
| **Jiang et al. *Enabling Agentic PCG with Harness-Controlled Local Models.* SSRN, Sept 2026 [A]** | **Compares tile edits with high-level tools: 6/18 vs 14/18 structural success over 18 requests to revise Zelda levels; both 100% valid** | Scores whether a request was met. The project page reports no expressive range, no character-grid condition, and no account of what the engine changed |
| Siper, Khalifa, Togelius. *Procedural Content Metageneration.* CoG 2026 [A] | Models write whole generators | Works on programs, not regions |
| Lemos, Chaimowicz. *Did You Get the Level You Asked For?* AIIDE 2026 [A] | Measures intent error on eight numeric Mario properties | Intent is numeric, not a described place |
| Her et al. *Zero-Shot 3D Map Generation with LLM Agents.* arXiv 2025 [A] | Actor and critic agents configure PCG tools | Fixed tool layer |
| Tang et al. *SpatialGrammar.* arXiv 2026 [A] | A layout language beats raw coordinates for 3D rooms | Indoor scenes, not games |
| Chen, Jhala. *Narrative-to-Scene Generation.* EXAG at AIIDE 2025 [A] | Stories to 2D tile scenes | Our own earlier work; cite in the third person for anonymity |
| Munk, Valdivia, Burelli. *High-Quality Generation of Dynamic Game Content via Small Language Models.* FDG 2026 [A] | Fine-tuned small models on narrow tasks | Supports the later small-model work |
| Hart. *Toward a Taxonomy of LLM Roles…* FDG 2026 [A]; Gallotta et al. survey, IEEE ToG 2024 [M] | Vocabulary and overview | Use to position the paper |

**Consequence.** "High-level tools beat tile edits" is no longer a new result.
The planned T0–T5 comparison in `GENERATION_PLAN.md` needs a different question.

## 3. Research questions this framework can answer

| | Question | Needs | Fit for January |
|---|---|---|---|
| **A** | **How much of a model's intent survives the engine, and how does the interface change that?** | Provenance logging, prompts, metrics | **Recommended** |
| B | Does giving a model stronger tools make its regions more alike? | Same data as A | **Include in A** |
| C | When a model is told why commands failed, does it repair its design or abandon it? | A, plus a retry loop | Stretch goal |
| D | Do a rubric-guided AI judge and a human reviewer agree, and where not? (`REGION_RUBRIC.md` already holds a decision log) | Many blind human ratings | Later; possible late-breaking paper |
| E | Do access rules between spaces give more sensible buildings than shortest-path repair? (`STRUCTURE_GENERATION.md`, option D) | New solver | Later |
| F | Does generating the next region from the player's actions change perceived agency, compared with ignoring them? | The whole MVP and a player study with ethics approval | Next full paper |
| G | Can play-trace patterns (Playspecs) express the story conditions a model writes? | Action log, conditions | After MVP tasks 1–4 |

The full system (F) isn't realistic for January: interactions, the action log,
story state and the generator link are all still to be built.

## 4. Recommended paper

**Working title:** *Bend, Break, Blame: Tracing Design Intent Between Language
Models and a Game Engine*

### Idea

A model proposes a region; the engine enforces its rules. Every proposal is
therefore negotiated, usually without a record. We make the record:

* **Bend**: a command is accepted but realised differently. Tiles are skipped
  because the ground disallows them, a layer is removed by a cascade, or
  `connect` opens a wall.
* **Break**: a command is rejected, or a document can't be parsed.
* **Blame**: each delivered tile is traced to its source: the model's explicit
  choice, a tool's expansion, a placement rule, or a repair.

### Questions and hypotheses

* **RQ1 (survival).** How does the interface change how much stated intent
  reaches the final region? *H1: composite tools break more often per command
  but satisfy more of the brief.*
* **RQ2 (blame).** Who authored the result? *H2: with composite tools, most
  tiles come from the tool, not from an explicit choice by the model.*
* **RQ3 (range).** Do stronger tools narrow the expressive range? *H3: they
  raise structural variety within a region but make regions more alike.*

Any of these could come out the other way and still be worth reporting.

### Design

* **Conditions:** *Grid* (whole region as characters), *Primitive* (tile, line,
  rectangle, place) and *Composite* (primitives plus paths, buildings, dress,
  caves and so on). These are T5, T0 and T1 in `GENERATION_PLAN.md`. The model
  never calls `connect`; the engine runs it afterwards, so repair can be measured.
* **Briefs:** 12 short place descriptions, each with a checklist of 5–8
  machine-checkable facts written **before** any generation ("at least three
  animals inside a closed fence").
* **Samples:** 12 briefs × 3 conditions × 20 seeds = 720 regions per model;
  one local open model and one hosted model.
* **Baseline:** scripts of random valid commands, to show what the engine
  produces with no intent at all.

### Measures

| Question | Measure |
|---|---|
| Survival | Share of checklist met before and after engine changes; commands failed; tiles requested but skipped |
| Blame | Share of non-background tiles by source; tiles changed by repair |
| Range | Openness, terrain entropy, structure share, distance from spawn to points of interest; coverage of that space, and distance between regions of the same brief |
| Validity | `--validate`, **always reported with content measures** (see the pilot) |

Use the brief as the unit of analysis (mixed-effects model or paired bootstrap
over briefs), since seeds of one brief aren't independent. Fix metrics and
exclusions before the main run.

### Contribution

1. A provenance method for generated game spaces: bend, break, blame.
2. A controlled comparison of three interfaces on open-ended places.
3. An open engine, briefs, checklists and generated corpus.

## 5. Evidence so far

**Repair matters even for careful scripts.** Building the ten example worlds
without their final `connect`:

| | Without `connect` | With `connect` |
|---|---|---|
| Worlds with a reported problem | 4 of 10 (01, 03, 05, 08) | 0 of 10 |
| Worlds with unreachable entities | 2 of 10 (05, 08) | 0 of 10 |

**Speed isn't a limit in the engine.** Building and validating all twenty
versions took about 0.1 s.

**Small-model pilot.** Local `gpt-oss`, low reasoning effort, one sample for
each of two briefs, on an M2 Max. This tests feasibility only; it says nothing
about which condition is better.

| Brief | Condition | Commands applied / failed | Time | Outcome |
|---|---|---|---|---|
| Hideout | Primitive | 49 / 3 | 27 s | valid |
| Hideout | Composite | 6 / 3 | 8 s | valid |
| Hideout | Grid | – | 6 s | "valid", but **empty except for the spawn** |
| Farm | Primitive | 30 / 18 | 12 s | spawn blocked |
| Farm | Composite | 12 / 11 | 11 s | spawn blocked, entities unreachable |
| Farm | Grid | – | 5 s | "valid", but **empty except for the spawn** |

What it taught us:

1. **Validity alone is misleading.** Two blank maps passed. Content checks are
   essential, and prior work that reports only validity can be questioned on this.
2. **Our prompt caused some failures.** The model copied notation from the
   documentation (`d*`, `[type=dirt]`), and the grid example used `ground: grass`,
   which the loader warns about. Use worked examples and fix these first, or the
   study measures our documentation.
3. **`connect` didn't fix a blocked spawn.** Decide whether that counts as a
   failure or whether repair should move the spawn.
4. At 5–27 s per region, 720 regions take roughly 1–5 hours on this machine.

## 6. Work needed

**Engine**

1. A source label per tile and layer, set by the editing API: model, tool,
   rule or repair.
2. Counts of skipped and cascaded tiles per command. Area edits currently skip
   disallowed tiles without reporting how many.
3. A list of what `connect` changed.
4. A machine-readable report (`--apply … --report out.json`).

**Study**

5. Prompts per condition, matched in length and examples; a runner that saves
   every prompt, output and setting.
6. Briefs with checklists, a checker, and expressive-range metrics.

### Schedule

| Dates | Goal |
|---|---|
| Dec 30 – Jan 2 | Agree the question; engine items 1–4; draft briefs and checklists |
| Jan 3 – 4 | Fix prompts on **separate practice briefs**; submit provisional metadata |
| Jan 5 – 7 | Freeze metrics; main runs; write related work and method |
| Jan 8 – 11 | Analysis and figures; final abstract and author list by Jan 11 |
| Jan 12 – 15 | Full draft; internal review |
| Jan 16 – 18 | Revise, anonymise, submit |

**Decision point, January 7.** If provenance logging or the prompts aren't
working, submit a 6-page late-breaking paper by March 8 instead. If time is
short, cut the second model first, then reduce to 10 seeds.

## 7. Risks

| Risk | Response |
|---|---|
| Reviewers see it as a repeat of Jiang et al. | Cite it first; lead with provenance and range, not success rate. **Read the full paper:** only its project page was read here. |
| Results reflect prompt quality | Matched prompts, separate practice briefs, prompts published |
| Findings only hold for this engine | Say so; define the method independently of this tile set |
| Checklists favour one condition | Write them first; have someone outside the project review them |
| No player evidence | Claim nothing about player experience |

## 8. Decisions for the team

1. Is question A the paper, and who are the authors? The list is fixed at metadata.
2. Which hosted model, and what budget?
3. Has anyone else submitted or planned overlapping work from this project?

## 9. Links

Section 2 items, by DOI (prefix with `https://doi.org/`):

* Tanagra `10.1145/1822348.1822376`, `10.1109/tciaig.2011.2159716` ·
  Expressive range `10.1145/1814256.1814260` ·
  Launchpad `10.1109/tciaig.2010.2095855` ·
  Endless Web `10.1145/2282338.2282375` · Smith 2014 `10.1145/2556288.2557341`
* Dormans 2010 `10.1145/1814256.1814257` ·
  Dormans and Bakkes `10.1109/tciaig.2011.2149523` ·
  Dormans 2011 `10.1609/aiide.v7i3.12477`
* Refining Operational Logics `10.1145/3102071.3102107` ·
  Defining Operational Logics `10.26503/dl.v2009i1.490` ·
  [Playspecs](https://ojs.aaai.org/index.php/AIIDE/article/view/12803)
* [PaSSAGE](https://www.cs.uky.edu/~sgware/reading/papers/thue2007interactive.pdf) ·
  Player Agency `10.1007/978-3-642-16638-9_26` ·
  Riedl and Bulitko `10.1609/aimag.v34i1.2449` ·
  Hartsook et al. `10.1109/cig.2011.6032020` ·
  Balint and Bidarra `10.1109/tg.2022.3216582`
* Sandhu and McCoy `10.1007/978-3-031-47658-7_24` ·
  Davern and Haahr `10.1007/978-3-031-47658-7_13` ·
  TropeTwist `10.1145/3555858.3563271` ·
  Playing with Data `10.26503/dl.v2016i1.801`
* Dungeon survey `10.1109/tciaig.2013.2290371` ·
  Search-based PCG `10.1109/tciaig.2011.2148116` ·
  PCGML `10.1109/tg.2018.2846639` · ASP for PCG `10.1109/tciaig.2011.2158545` ·
  Horswill and Foged `10.1609/aiide.v8i1.12511` ·
  WaveFunctionCollapse `10.1145/3102071.3110566` ·
  Level repair `10.1609/aiide.v16i1.7424`
* Constrained expressive range `10.1145/3723498.3723845` ·
  The Right Variety `10.1145/3582437.3582453` ·
  Mariño et al. `10.1609/aiide.v11i1.12785` ·
  Endrovski et al. `10.1145/3815598.3815682`
* Sentient Sketchbook `10.1109/cig.2014.6932873` ·
  MAP-Elites dungeons `10.1109/cig.2019.8848022` ·
  Friend, Collaborator `10.1145/3290605.3300854` · Danesh `10.1109/tg.2021.3078323`
* Karth `10.26503/dl.v2018i1.949`, `10.26503/todigra.v4i3.106` ·
  Dawson `10.26503/dl.v2025i3.2555` · Betts `10.26503/dl.v2011i1.601`
* Todd et al. `10.1145/3582437.3587211` ·
  [MarioGPT](https://arxiv.org/abs/2302.05981) ·
  Practical PCG `10.1109/cog57401.2023.10333197` ·
  [Word2World](https://arxiv.org/abs/2405.06686) ·
  Whitehead et al. `10.1145/3723498.3723788`
* [Agentic PCG](https://zehua-jiang.github.io/AgenticPCG/) ·
  [Harness-controlled local models](https://zehua-jiang.github.io/Local-Deployable-AgenticPCG/) ·
  [Metageneration](https://arxiv.org/abs/2608.17947) ·
  Lemos and Chaimowicz `10.1609/aiide.v22i1.43587` ·
  [Zero-shot 3D maps](https://arxiv.org/abs/2512.10501) ·
  [SpatialGrammar](https://arxiv.org/abs/2604.27555)
* [Narrative-to-Scene](https://arxiv.org/abs/2509.04481) ·
  Munk et al. `10.1145/3815598.3815605` · Hart `10.1145/3815598.3815694` ·
  Gallotta et al. `10.1109/tg.2024.3461510`

*Summerville 2018 and Osborn et al. 2019 are in the AIIDE proceedings; take
their DOIs from the AAAI site when building the bibliography.*
