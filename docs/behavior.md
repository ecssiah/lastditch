# Agent behavior and the Rule system

## Status

Design only. Nothing here is built. This file is where the design decisions about agent
behavior are made and kept. Each decision is marked Decided, Recommended (my proposal,
waiting for a yes or no) or Open. When something is built, its description moves into
docs/data_model.md and the README, and this file keeps the reasoning.

## Goals

- Agents act from their own traits, seen against the Rules of their tribe and their own
  perception of the environment. Two agents under the same Rules, in the same place, may
  do different things, and the difference can be traced to who they are and what they have
  seen.
- Rules are built from a small set of reusable parts. Adding a Rule is writing a row of
  data from a catalog, not writing a new decision routine. Adding a part is rare, and every
  Rule benefits from it.
- Rules shape choices and never give orders. A Rule is something an agent weighs, and an
  agent may weigh it badly.
- The judge gets no god view. The judge learns about the tribe only from what agents
  observed and report. The design must make that the natural path, not a rule to remember
  at every screen.
- The simulation stays deterministic, fixed-capacity, arena-allocated, snapshot-able and
  searched near, never everywhere. Decisions run on slow clocks, staggered by actor key.
- We can observe it ourselves: a headless run must show why a tribe behaves as it does, in
  figures.

## Where we start

survival_choose_activity in src/app/survival.c is a fixed priority ladder. An agent rests if
tired or hungry, trades if economic and the store is short, scavenges if wealth is below the
reserve, worships if religious and devotion is short, builds, and otherwise rests. The Focus
(FOCUS_TABLE) is a row of levers that move the thresholds of that ladder.

Worth keeping:
- Hard survival gates come first. Nobody works themselves to death for a Rule.
- Levers are read where agents decide, and never applied to agents directly.
- Agents choose an ActivityType and the task system plans the steps. The new system decides
  what to do, not how to walk there.

What this design replaces:
- Every agent is the same. The only individual input is the specialization, a class the
  tribe hands out, so all variation of behavior is a class difference.
- Agents read the nation's books. They decide from nation_rations, nation_components,
  nation_pile_value, nation_devotion and nation_stability: exact, tribe-wide figures no one
  inside the tribe could know. That is a god view held by the agents, and it would leak
  straight into any report the judge is given.
- A Rule is a hand-written column. Each new rule means a new lever and new code in
  survival.c, and levers cannot combine in ways we did not plan.

## The shape of the system

One pipeline runs when an agent decides:
- Traits, needs and body, beliefs from perception, and the Rules the agent knows are the
  inputs.
- Considerations turn the inputs into a score for each option.
- The agent chooses an option, which becomes an ActivityType, which the task system turns
  into tasks.
- The outcome feeds back: other agents may observe it, the agent's experience changes, and
  the tribe's stability and devotion move.

Five parts, each a table or a function with one job:
- Traits: who the agent is. Mostly fixed numbers.
- Perception: what the agent has seen, kept as dated beliefs. The only input from the world,
  apart from the agent's own body.
- Rules: what the judge set, held as rows of reusable cells, and how well each agent knows
  them.
- Deliberation: considerations turn traits, beliefs and Rules into a score for each option,
  and the agent picks.
- Consequence: what the choice does, who sees it, and how that feeds back.

## Part 1: Traits

### What a trait is

A trait is a bounded number, read by considerations as a weight. A trait never tests
anything by itself and never appears in survival.c as an if on its value. It appears only
in the trait weight table (Part 4), which is data.

### Options for storing traits

- A handful of named columns on the actor table, one u8 each. Simple, fast and easy to read
  in a debugger. But every new trait touches actor_table_init, insert and delete_row, the
  save version and the docs.
- One block of u8 per actor in a TraitTable, indexed by a TraitType enum. One place to add
  a trait (an enum row and a catalog row), loops over all traits are trivial and weight
  tables are natural. Slightly less obvious in a debugger, and a second table to keep in
  step with the actor table.
- Discrete tags such as brave or greedy. Easy to explain to a player, but they cannot be
  blended and are coarse. Tags can be derived from the numbers for display.

Recommended: the TraitTable. Values run 0 to 255 with 128 neutral. Every agent gets a row
on insert, as the existing rule for tables keyed by actor_id says.

### Which traits

Each trait is chosen because some consideration will read it. A trait nothing reads is cost
without behavior, so the list is short and grows only with a consideration that needs it.

- Loyalty: inclination to follow the judge's wishes unobserved. Read by the internal
  channel of every Rule.
- Conscientiousness: persistence and dutifulness. Read by Rules, by staying at long work,
  and by shirking when unwatched.
- Courage: willingness to take danger. Read by scavenging depth and by fighting versus
  fleeing; COMBAT_RETREAT_SHARE becomes personal.
- Caution: weighing the risk of loss. Read by the risk term of every danger.
- Piety: pull of worship. Read by the worship option and by religious Rules.
- Greed: value placed on gain. Read by opportunity terms and by the temptation to take.
- Sociability: how much the agent follows what others do. Read by the peer term, the
  everyone-does-it consideration.
- Industry: appetite for work against rest. Read by the rest thresholds, which is what
  rest_below is today.
- Temper: aggression and resentment. Read by the reaction to sanction and to opposing
  tribes, and by the size of the decision noise.

Ethnicity is not a scalar and does not belong in the weight table. It is a categorical id
used for in-group and out-group effects through an affinity table (ethnicity by ethnicity,
giving a value from -1 to 1). Today an actor's ethnicity is simply its nation, so it starts
as a copy of nation_type. Keeping it a separate column lets a later feature (captives,
immigrants, mixed tribes) make the two differ without a rewrite.

### Where traits come from, and whether they move

- Fixed at creation, drawn from an actor-keyed stream as GENDER_SEED does. Deterministic,
  stable and easy to test. Agents cannot grow.
- Fixed, plus heredity and upbringing: a child's traits blend its parents' and its tribe's
  culture, plus noise. Gives generations meaning, which matters once the day length is
  retuned. Needs parent keys and more tables.
- Drifting with experience: a battle won raises Courage a little, a punishment raises
  Caution. This is the experience and advancement feature CLAUDE.md already plans. Needs
  bounds, rates and tests against runaway drift.

Recommended: start fixed, with a tribal distribution (each nation draws traits around a
mean set by its character, so the Bear is cautious and the Eagle bold and tribes differ at
once). Design the table so experience drift can be added as one function with a slow rate
per trait, and heredity after that. A new TRAIT_SEED, drawn per actor with
population_seed_stream, means one actor's traits never shift anyone else's.

## Part 2: Perception

This part has the most at stake, because it decides what the judge may ever be told.

### The problem

Agents today decide from exact tribe-wide figures. Replacing them with per-agent
observation costs memory and complexity. Keeping them breaks the no-god-view goal the
moment a report system exists, because the agents' report would be the nation's books under
another name.

### Options

- Keep the omniscient aggregates for the agents and filter only what the judge sees.
  Cheapest, but agents are omniscient: no ignorance, no rumor, no scouts, and reports stay
  a lie of presentation.
- A full per-agent belief state, a world model for each agent. Richest, but memory and time
  grow with agents times facts, and it is hard to bound and to snapshot.
- A shared tribal knowledge board of dated observations, fed only by what some agent saw.
  Cheap, reports come straight from it, and knowledge ages. But all agents of a tribe see
  the same board, so there is no individual ignorance unless access is gated.
- A hybrid. Each agent keeps a small fixed ring of its own observations, and a tribal board
  holds what has been shared. Own sight is private, sharing is an event with a cost, and the
  board is the source for reports to the judge. Most realistic and bounded, but two stores
  and sharing rules to design.

Recommended: the hybrid, built in two steps. First the per-agent ring of observations.
Then the tribal board, filled by sharing events: when two agents of a tribe are near each
other (found with actor_grid_find, never a scan), or one returns to the temple, the fresher
facts are copied. Staleness comes free, since an observation has a step and confidence
decays with age. Starting with the board alone is acceptable if the hybrid is too much for
the first cut, because the private layer only adds underneath it with the same row shape.

### What an observation is

A row of fixed shape, so any system can emit one without new tables. Its columns are the
observer (an actor key), a kind, a subject (the actor, nation or place seen, by kind), a
value (a count, a strength or a share, in fixed point), a place (floor, x, y) and the step
when it was seen.

Kinds to begin with, matched to what the existing systems can actually see from the
agent's position:
- Store seen: an agent that visits the storage block sees the rations and water there.
- Yard seen: an agent in the yard sees the piles.
- Danger seen: raiders or another tribe's soldiers on a floor, with a strength estimate.
- Opportunity seen: a server block, a body to loot, an open project, found while scavenging
  or passing.
- Act seen: another agent worshipped, scavenged, shirked, fought, fled, was punished or
  died.
- Rule enforced seen: a sanction or reward was handed out.
- Ship seen: the trader's phase.

Strength estimates of opposing tribes and raiders must be estimates, from what is visible
(armed or not, shield bar, how many seen), with an error that shrinks with the observer's
experience. They are never the true level.

### Events, not polling

Observations are produced as events by the system where the thing happens. Combat emits a
fight seen, the death of an agent emits a death seen, worship emits a worship seen. They are
delivered to observers found with the near searches (actor_grid_find, structure_grid_find).
This respects the search-near rule and costs nothing for things nobody sees. A system that
does not emit an event is invisible, which is the right default.

### The environment term

Considerations (Part 4) never read the world. They read the agent's beliefs, the folded
view of its observations. A belief read returns a value and a confidence. If there is no
observation the belief is unknown, and a trait decides what that is worth: Caution turns
unknown into danger, Courage and Greed turn it into opportunity. This is where complex
behavior from individual traits first shows up, at no extra cost.

### Needs and the body

An agent's own hunger, thirst, rest and wounds are not perception. They are felt and read
exactly from the need table and the actor, and they stay as hard gates (Part 4).

## Part 3: The Rule system

### What we need from it

- New Rules from existing parts, without new decision code.
- Rules that combine without a combinatorial explosion of special cases.
- Rules that act only through agents' own choices.
- Rules the agent knows about in a way that can fail: unknown, misread or disbelieved.
- Rules that carry enforcement, because whether anyone is watching is half of why agents
  obey.

### Options for representing a Rule

- One lever column per Rule, as FocusRecord is today. Trivial and fast, but it does not
  scale. Each Rule is new code in survival.c, Rules cannot be composed, and there is no
  knowledge or enforcement.
- Rules as small C functions registered in a table. Total freedom, but every Rule is
  bespoke code, which is the reinvent-the-wheel problem. Parameters are hard to snapshot and
  a Rule cannot be listed for a player.
- A scripting language or DSL parsed at run time. Forbidden, since C and SDL are the only
  dependencies. A data file read through the preprocessor (data/*.def) is the allowed
  substitute.
- Rules as rows of composable cells, interpreted by one evaluator. Extending is data, the
  evaluator is written and tested once, snapshots are plain tables and the Rule page can
  list them. The cell vocabulary has to be right before it is rich, and some odd Rules will
  not fit and will need a new cell.

Recommended: rows of composable cells.

### The cell vocabulary

A Rule is one row of a per-nation RuleTable with a fixed capacity, made of these cells. Each
is a small enum or number, and each has one meaning wherever it appears.
- Subject: what the Rule is about. An ActivityType, a place (a floor range, the temple, the
  yard), a resource (rations, server blocks), an act (flee, fight, take, share) or a class
  of person.
- Scope: whom it binds. Everyone, a specialization, adults, a band of a trait (for example
  the unloyal), an ethnicity, or the judge's household.
- Stance: what it asks. One signed number from discourage to encourage, with Forbid and
  Require as its extremes.
- Magnitude: how much it matters. A fixed-point number that is the Rule's weight in the
  score.
- Condition: when it applies. Always, stability below some value, store short, threatened,
  the ship open. Written with the same belief reads considerations use, so there is no
  second vocabulary.
- Enforcement: who checks and how hard. The watchers (judge, soldiers, peers, none), the
  chance an act is seen, and the sanction. The chance is not a free random roll: it comes
  from whether anyone with the right role was near (Part 2).
- Incentive: what compliance earns, such as credit, standing or devotion. The mirror of
  enforcement.
- Duration: how long it lasts. Standing, until a step, or until a condition.

A Focus becomes a bundle of Rule rows (a preset of cells) plus its effect on stability and
devotion. The three Foci the game has are the first catalog entries, and that is the test of
the design: the vocabulary must express them without changing how the tribes fare (see
Migration).

A Rule has exactly three kinds of effect, so every Rule has the same small set of ways in:
- Weight: add stance times magnitude to the score of options matching the subject. This is
  the main way.
- Limit: lower or raise an allowance that availability reads, such as structure_limit, the
  scavenge floor or the reserve. This is what Population.nation_structure_limit is now.
- Sanction or reward: enforcement hands out an outcome when an act is seen (Part 5).

No Rule can set an agent's activity directly. That is what keeps the rule that Rules never
give orders.

### Combining Rules

Rules add. Each applicable cell contributes a signed number to an option's score, and the
sum is what the agent weighs. Addition is commutative, so the result does not depend on the
Rules' order and no priorities between Rules are needed. Conflict is resolved by the agent's
traits, which is the point: when two Rules pull in opposite directions, Loyalty and
Conscientiousness decide which wins for this agent. Rows are still evaluated in ascending
row order, so that floating-point sums stay bit-identical across builds.

### How an agent knows a Rule

A Rule row exists in the nation's table, but whether an agent acts on it depends on three
agent-side numbers, held in a per-agent RuleKnowledgeTable.
- Knowledge, from 0 to 1. Rules are learned by being promulgated (the judge sets one, agents
  near the judge or the temple hear it, and they tell others like any other fact) and by
  being seen enforced. A new Rule starts unknown to most agents and spreads, which is a free
  source of delay and drama.
- Legitimacy: how much the agent thinks the Rule and the judge deserve obedience. It rises
  with Loyalty, with the tribe's observed stability and fortune, and with fairness (does
  the judge's own household obey?). It falls when Rules are seen broken without result.
- Perceived enforcement, from 0 to 1, taken from the agent's own observations: it saw
  sanctions handed out, or it saw the same act go unpunished. This is emergent norm erosion.
  A Rule nobody enforces fades without anyone writing that.

### How a Rule is set

The Rule page now sets one Rule. A new Rule is a catalog entry the player selects and tunes
(a stance, a scope, a magnitude) through the same function an AI judge calls, following the
existing rule that every rule the player can set, a judge sets through the same call. The
page may show a Rule's cells, which are the judge's own design, but never its effects on the
tribe. Open: how many Rules can be active at once (a legislative capacity is a natural
limit, in the spirit of nation_structure_limit), and whether the player composes cells
freely or only chooses from a catalog. Recommended: catalog first, free composition later.

## Part 4: Deliberation

### Options for deciding

- A priority ladder, as today. Predictable and easy to debug, but all agents are alike and
  every new concern is a new rung and a new interaction.
- Behavior trees. Familiar and readable, but they are authored structure. Traits become
  more if nodes, and the combinatorics we want to avoid come back.
- Goal-oriented planning. Handles multi-step goals, but the task system already does the
  how, and planning per agent is costly and hard to bound.
- Utility scoring with considerations. Traits and Rules enter as weights on a shared set of
  terms. A new concern is a new term, and scores can be shown, tested and tuned in figures.
  It needs tuning, and scores are opaque unless we log them.
- Norm-aware belief-desire-intention agents. Closest to the literature on agents and norms,
  but heavy. Its useful core, beliefs from observation and norms with enforcement, is
  already in Parts 2 and 3.

Recommended: utility scoring. It is the only one in which Rules and traits meet through
numbers instead of code paths, which is what lets us extend without redoing the work.

### The scoring

For each option, the agent computes a score. To begin with the options are the five
ActivityType values, plus a few stance options such as shirk. The score is the sum of two
parts.
- For each consideration: the trait weight for that consideration times the consideration's
  value for this option, given the agent's beliefs and body.
- For each applicable Rule cell: stance times magnitude times whether it applies, times the
  sum of an internal channel and an external channel.

The two channels:
- Internal: knowledge times legitimacy, weighted by Loyalty, Piety and Conscientiousness
  according to the Rule's subject.
- External: knowledge times perceived enforcement times the sanction, weighted by fear
  (Caution, and low Courage).

The two channels are the point. A loyal, dutiful agent follows a Rule when no one is
watching. A cautious one follows it when someone is. A bold, greedy one follows neither
unless the sanction is high and seen. The same Rule makes a tribe of different people
behave differently, and the mix is the character of the tribe.

Terms:
- Considerations are the shared terms, each a bounded number from beliefs and body: need,
  expected gain, danger, effort, distance, peer behavior, standing, fatigue. They are
  written once and used by every option. This is the do-not-reinvent-the-wheel part: a Rule
  about a new activity needs no new consideration unless the activity brings a new kind of
  cost.
- The trait weight table gives, for each consideration and trait, a weight, held in a .def
  file and defaulting to 1. Tuning an agent's character is editing numbers.
- Hard gates run first and are not scored: starving, exhausted, wounded, being attacked. The
  score ranks only the options the body allows. This also keeps survival from ever being a
  Rule problem.

### Choosing

Take the highest score with a small deterministic per-agent perturbation, from a stream
seeded by the actor key and a decision counter (a new DECISION_SEED, through
population_seed_stream, so it never moves another agent's draw). The Temper trait sets the
noise: steady agents pick the best, impulsive ones sometimes pick the second. Ties break by
option index. Without noise, a hundred identical situations give a hundred identical
answers and tribes move in lockstep.

Hysteresis: an agent keeps its current option unless another beats it by a margin, the
pattern is_resting already uses for rest, so scores near a tie do not make it flip on each
decision.

### Cadence and cost

Decisions run when the agent's task list is empty or when interrupted, as now, staggered by
actor key through population_is_deciding. With five options, about ten considerations and a
handful of Rules, a decision is a few hundred multiplies. At hundreds of agents this is a
rounding error beside navigation.

### Explaining a decision

The agent stores, per decision, the top contributing term (a consideration or a Rule) in a
derived column. This does three jobs. The headless report can say why tribes behave as they
do. Debug mode can show it. And the agent can say it truthfully when the player talks to it
("I am at the temple because the judge asked for prayer"), which is the only honest source
of information the judge will have. It is never shown except when the agent is the one
speaking.

## Part 5: Consequences and feedback

A choice has outcomes, and outcomes close the loop:
- Seen or unseen. Acts emit observation events (Part 2). Enforcement is not a dice roll but
  a check of who was near with a role that can sanction. A soldier at the gate catches what a
  farmer does not.
- Sanction and reward. Handed out through existing systems (credit, a message, a fight, a
  change to the tribe's stability) and recorded as observations, so that others learn the
  Rule has teeth.
- Tribe measures. judge_update already moves stability and devotion from agents'
  wellbeing, devotion and the focus. It should also move them from compliance: a tribe whose
  Rules are broken without result loses stability, and one whose Rules are honored gains it.
  These stay hidden from the player.
- Experience. An agent's traits drift a little with what happened to it (Part 1).
- Defection, later. At low legitimacy and low stability the options include leaving the
  tribe, stealing or turning on the judge's household. These are ordinary options with
  ordinary scores, unlocked by condition cells, which is why the system should be able to
  express them from the first day.

## Information the judge sees

The rule that holds this together: the judge's screens read observations, never tables of
truth.
- The Rule page shows the Rules the player has set (their cells) and nothing about their
  effect.
- A later report system is a function from the observation boards to text. Each line names
  its source agent and its age, for example: Marta, at the yard, two days ago, said the
  piles were nearly bare. Reports are generated when an agent returns or is asked, and then
  age in place. They are never refreshed from the truth.
- The headless report may keep showing truth. It is for us, and CLAUDE.md already allows it.

## Cost, memory and determinism

- Fixed capacity everywhere. The TraitTable holds a fixed number of bytes per agent. The
  ObservationTable is a ring of a fixed number of rows per agent. The tribal board has a
  fixed number of rows per nation. The RuleTable has a fixed number of rows per nation. The
  RuleKnowledgeTable has a fixed number of small rows per agent. All come from the
  Population arena, are set up in a fixed order in population_init_tables, and bump
  SAVE_FORMAT_VERSION. The sizes are an open parameter.
- No pointers and no allocation in play. Everything is an index into a table.
- Floating point. The determinism flags already hold the builds together, and sums run in
  ascending row order. Fixed-point u8 or s16 for stored beliefs and traits keeps snapshots
  small and bit-stable.
- New random streams (TRAIT_SEED, DECISION_SEED) are drawn per actor key, so adding them
  shifts no existing draw.
- Search near. Observation delivery and sharing use actor_grid_find, with no scan.

## A worked example

Rule A is no scavenging below floor 10, a Limit plus a Weight. Its subject is scavenging at
floors below 10, its scope is everyone, its stance is -0.8, its magnitude 1.0, and
soldiers at the tower stairs enforce it with a credit sanction.
- Ana has high Loyalty and middling Caution. She knows the Rule and has seen a sanction.
  Floor 11 and below score very low through both channels, so she stays above.
- Bram has low Loyalty, high Greed and high Courage. He knows the Rule, saw nobody at the
  stairs, and saw a rich block on floor 12. His internal channel is weak, his external
  channel is weak because he saw no watcher, and the opportunity is high, so he goes down.
  Someone sees him return, the observation spreads and a sanction may follow.
- Cid has middling Loyalty and high Caution. He does not know the Rule and has never been
  below floor 10. He never considers it. This is compliance by ignorance, a different thing
  from loyalty, and the headless report can tell them apart.

Rule B is a tithe: each adult gives one block in four to the yard. It has a positive stance
on depositing and a negative stance on keeping, and devotion as its incentive. These are the
same cells with a different subject, and not one new consideration. A Rule that does need
a new part shows the cost: a Rule about which floor to build on needs a subject for places
and a consideration for site value, which is exactly the right place to add them.

## Migration

Each step must leave the game working and the numbers explainable, in the order CLAUDE.md
prescribes: make check, then headless runs before and after.

- Step 1: traits and the weight table, all agents neutral. Add the TraitTable. Nothing reads
  it yet. Tests and save version.
- Step 2: considerations and utility choice, behavior-preserving. Rewrite
  survival_choose_activity as scores over the same inputs, with neutral traits, and match the
  headless baseline (six months and a year, each tribe's agents, deaths, stability,
  devotion, credit and projects). Differences must be small and explained. This is the
  regression anchor for everything after.
- Step 3: Rule cells. Express the three Foci as Rule bundles, matching the baseline again.
  The Rule page lists a nation's active Rules by their cells.
- Step 4: perception. Replace the nation-wide figures read by considerations with beliefs,
  one input at a time (store, wealth, danger, opportunity), starting with the store, because
  it is the one a visit tells. Expect the numbers to move, and use the headless report to
  tune.
- Step 5: individuality. Turn on trait distributions per nation and the noise, add the
  per-agent decision reason, and add trait means, compliance and reasons to the headless
  report.
- Step 6: knowledge and enforcement. The RuleKnowledgeTable, promulgation and observed
  sanctions.
- Step 7: reports to the judge, from the boards.
- Step 8: drift and heredity, then defection options.

Steps 1 to 3 change no play and give a safe base. Step 4 is the first large change. Steps 5
and 6 are where the design pays off.

## Decisions and open questions

### Recommended, for a yes or no

- Utility scoring with shared considerations and a trait weight table (Part 4).
- Rules as rows of composable cells with three kinds of effect only: weight, limit and
  sanction (Part 3).
- Traits as a block of u8 in a TraitTable, with ethnicity categorical and an affinity table
  (Part 1).
- Perception as dated observations: a private ring per agent plus a shared board filled by
  sharing events, delivered as events through the near searches (Part 2).
- Two channels of compliance, internal (Loyalty, Piety, Conscientiousness) and external
  (fear of a seen sanction), so one Rule yields different behavior by agent.
- Hard survival gates outside the scores.
- Migration in the order above, with the behavior-preserving steps first.

### Open

- Trait list. Are the nine in Part 1 right, too many, or missing any (Honesty, Curiosity,
  Compassion, Pride)? Each needs a consumer, so name what it should change.
- Option set. Activities only to begin with, or include shirk, defect, steal and flee as
  options from the first cut? Recommended: activities plus shirk (doing less than asked) to
  test enforcement, and the others after.
- Memory budget. Ring size per agent (suggested 16 observations), board size per nation
  (suggested 256 rows), Rule capacity per nation (suggested 16) and Rule knowledge per agent.
  The Population arena has about 7.5 MB of headroom at present (44.5 of 52 MB).
- Ethnicity. Is it the nation until captives or immigration exist (recommended), or should
  tribes be mixed from the start?
- Rule authoring by the player. Catalog presets first (recommended) or free composition of
  cells? How many Rules at once?
- How reports reach the judge. On the Rule page, by messenger, by agents who walk to the
  judge? This can wait until step 7 of the migration, but it fixes how much sharing Part 2
  has to model, in particular whether agents go to the judge.
- Should a belief about a number be a value with a confidence, or a value alone aged by its
  step? The first is more faithful and the second cheaper. Recommended: value plus step, and
  compute confidence from age and the observer's experience.
- Do the AI judges also act through Rule cells? Recommended yes: the same call the player's
  page uses, as the ruling system already requires, with the temperament table choosing
  starting Rules. AI judges then need a small decision of their own about which Rules to
  set. That is the next system after this one.
