# UXAgent Research Reference and CiderMem Evidence-Adapter Design

**Status:** Research reference and design proposal only  
**Repository scope:** CiderMem memory foundation  
**Implementation status:** No UXAgent runtime, browser automation, LLM provider, or evidence adapter is implemented by this document.

## 1. Purpose

This document records UXAgent as prior art and defines a cautious path for representing simulated usability evidence in a future CiderMem integration.

CiderMem is a persistent-memory foundation. It is not a game engine, browser automation framework, usability-testing product, or human-subject research platform. The integration described here is an evidence-ingestion boundary only. It must not change CiderMem's existing trust, byte-budget, transaction, or provenance contracts.

The central research workflow worth studying is:

**Persona → Task/Journey → Interaction Trace → Findings → Human Validation**

The workflow is a conceptual adaptation, not a claim that CiderMem implements UXAgent.

## 2. Primary research reference

### Published CHI Extended Abstract

Yuxuan Lu, Bingsheng Yao, Hansu Gu, Jing Huang, Zheshen Jessie Wang, Yang Li, Jiri Gesi, Qi He, Toby Jia-Jun Li, and Dakuo Wang. “UXAgent: An LLM-Agent-Based Usability Testing Framework for Web Design.” *Proceedings of the Extended Abstracts of the CHI Conference on Human Factors in Computing Systems (CHI EA '25)*, 2025.

- DOI: https://doi.org/10.1145/3706599.3719729
- ACM publication record: https://dl.acm.org/doi/10.1145/3706599.3719729
- Bibliographic record: https://hcirxiv.org/2025.chi-ea.246/
- Demonstration: https://uxagent.hailab.io/

The published abstract describes an LLM-agent module and universal browser connector, with simulated personas and qualitative, quantitative, and video-recorded outputs. The published abstract reports a heuristic evaluation involving five UX researchers. It frames the system as a way to evaluate and iterate on a usability-study design before conducting a real human-subject study.

### Later arXiv version

A later, separately versioned preprint is available at https://arxiv.org/abs/2504.09407. The arXiv record identifies version 3 as revised on 19 September 2025 and describes a Persona Generator, LLM Agent, Universal Browser Connector, and Result Viewer. Its abstract reports a heuristic evaluation with 16 UX researchers.

**Citation discipline:** Do not combine the five-researcher result from the CHI EA publication abstract with the 16-researcher result from the later arXiv v3 abstract as if they were one study/version. Cite the exact version supporting each statement.

## 3. Reference implementation observations

The public reference repository is https://github.com/neuhai/UXAgent.

Its README documents:

- Persona-driven, task-oriented browser interaction.
- A Playwright/Chromium browser setup.
- Single-agent and batch execution.
- Configurable persona counts, concurrency, tasks, and questionnaires.
- Run artifacts including logs, session traces, screenshots, and aggregate metrics.
- External model-provider credentials for live agent execution.
- MIT license declaration in the repository README.

These are observations about that repository's documented implementation, not dependencies or requirements for CiderMem.

Do not copy or vendor UXAgent code as part of this work. Before any future code reuse, independently verify the current repository license, file-level notices, dependency licenses, and the exact source revision. A repository-level MIT declaration does not automatically settle third-party asset or dependency rights.

## 4. What the research does and does not establish

### Supported use

Simulated agents can be useful for preliminary exploration, checking task wording, exercising a prototype, generating candidate friction points, and preparing questions for human evaluation.

### Not established

The cited work does not establish that simulated agents are statistically representative of a target population, that their reported experiences are equivalent to human experiences, or that they can replace human-subject usability research.

A generated persona is a test configuration, not a recruited participant. A model-generated explanation is generated text, not reliable access to a human participant's mental state. A successful scripted run is not proof that a real user can complete the task.

All reports must label simulated evidence explicitly and keep it separate from evidence collected from real people.

## 5. CiderMem integration boundary

The future adapter, if approved and implemented, should be a narrow ingestion client:

1. Receive a completed run from an external simulator or deterministic test harness.
2. Validate its envelope and required provenance fields.
3. Preserve the original trace or a content-addressed reference to it.
4. Submit a normalized evidence record through a future, documented CiderMem write API.
5. Retrieve the stored record by stable identifier and verify its digest.
6. Never reinterpret simulation output as human-origin evidence.

The adapter must not:

- Launch browsers, spawn agents, or call model-provider APIs.
- Add mandatory network access to CiderMem.
- modify the CiderMem trust hierarchy or assign trust-zone ownership by guesswork.
- silently promote synthetic findings into authoritative facts.
- execute actions based on generated findings.
- store API keys, cookies, authentication headers, or raw secrets in evidence records.
- claim that persistence, transactions, retrieval, or crash recovery work until those CiderMem phases are implemented and tested.

### Current implementation constraint

The current P1 gate defines provenance requirements including session ID, source channel, timestamp, SHA-256 digest, and parent reference. It also marks the transactional store, trust enforcement, persistence, and crash recovery as not implemented. Therefore this document proposes no callable CiderMem API and does not claim that evidence can currently be written to or recovered from CiderMem.

The adapter must wait for a stable store API and a reviewed provenance contract. It must not bypass those gates with direct file writes.

## 6. Proposed evidence envelope (non-normative)

The following fields are a design checklist, not a committed JSON schema or current CiderMem ABI.

| Field | Meaning | Validation expectation |
|---|---|---|
| `record_id` | Stable evidence-record identifier | Unique and immutable |
| `run_id` | Simulation or study-run identifier | Required; stable across a run |
| `scenario_id` | Task/journey definition identifier | Required |
| `persona_id` | Synthetic persona configuration identifier | Required for simulated records |
| `evidence_origin` | `simulated` or `human` | Required; never inferred |
| `source_system` | Tool or harness that produced the record | Required |
| `source_revision` | Exact tool/config revision | Required when available; otherwise explicitly unknown |
| `started_at`, `ended_at` | Run interval | UTC timestamps; validate ordering |
| `trace_digest` | SHA-256 of canonical trace bytes | Recompute and compare |
| `trace_ref` | Content-addressed trace location or embedded trace | Must resolve and match digest |
| `outcome` | Task outcome and explicit success criteria | Machine-checkable where possible |
| `findings` | Reviewer observations linked to trace evidence | Each finding cites trace steps/artifacts |
| `review_status` | Unreviewed, machine-reviewed, human-reviewed, rejected | Explicit state transition |
| `human_validation_ref` | Separate human validation record, if one exists | Must not be fabricated or merged into synthetic trace |

Do not put private participant information into synthetic persona records. For actual human research, collection, consent, retention, access, and de-identification requirements must be handled by the responsible research process before data reaches CiderMem.

### Canonicalization and integrity

A future adapter must define canonical serialization before hashing. It must specify UTF-8 handling, object-key ordering, numeric representation, timestamp normalization, and treatment of absent versus null fields. Hashing arbitrary JSON text without a canonicalization rule is not sufficient.

Large screenshots, video, and trace bundles should normally be stored as external content-addressed artifacts with digest and size metadata. The CiderMem arena must not silently exceed its configured physical byte budget to accommodate media.

## 7. Evidence separation and review rules

Use distinct origin labels and query filters for:

- **Synthetic evidence:** generated persona, agent, or model behavior.
- **Human evidence:** observations or feedback actually collected from human participants.
- **Deterministic test evidence:** outputs from scripted tests with known inputs and expected outcomes.
- **Reviewer conclusions:** interpretations made by a human reviewer, linked to the underlying evidence.

Never merge these categories into one undifferentiated confidence score.

A synthetic finding may become a candidate issue. It becomes a validated usability finding only after the required independent validation step has been completed and recorded. Human validation must point to its own evidence record; it must not overwrite the synthetic source record.

## 8. Security and privacy requirements

- Default to offline deterministic fixtures for adapter development.
- Make live model calls opt-in and external to the CiderMem core.
- Do not commit provider keys, browser profiles, cookies, session tokens, or private user data.
- Apply URL allowlists and action permissions in any future browser harness.
- Keep artifact paths within an explicitly configured output root.
- Bound trace size, step count, artifact count, and payload length before ingestion.
- Treat persona text, web content, screenshots, and model output as untrusted data.
- Escape rendered findings; never execute content from a trace.
- Record tool, model, prompt/config, and scenario versions when available.
- Preserve a clear deletion/retention policy for human-origin research records.

## 9. Phased implementation plan

| Stage | Deliverable | Exit condition |
|---|---|---|
| UX-REF-01 | Research reference and evidence taxonomy | Citation/version distinctions and limitations reviewed |
| UX-REF-02 | Stable CiderMem provenance/write contract | P1 store API and provenance rules implemented and tested |
| UX-REF-03 | Offline evidence-envelope validator | Schema, canonicalization, size limits, and negative tests pass |
| UX-REF-04 | Read/write adapter | Uses only the public CiderMem API; digest round-trip tests pass |
| UX-REF-05 | Trace artifact handling | Content-addressed media, bounded storage, and cleanup tests pass |
| UX-REF-06 | Human-validation linkage | Synthetic and human records remain separate and auditable |

No later stage is implied to be complete by merging this reference document.

## 10. Acceptance checklist for this document

- [x] Records the CHI EA '25 publication and DOI.
- [x] Separates the published five-researcher abstract from the later arXiv v3 abstract's 16-researcher report.
- [x] Describes the public UXAgent repository as a reference, not a dependency.
- [x] Defines synthetic, human, deterministic-test, and reviewer evidence separately.
- [x] Maps a future adapter to CiderMem's provenance direction without inventing a current API.
- [x] Preserves the current P1 implementation gate; no persistence or adapter implementation is claimed.
- [x] Includes security, privacy, integrity, and bounded-storage requirements.

## References

1. Lu et al., “UXAgent: An LLM-Agent-Based Usability Testing Framework for Web Design,” CHI EA '25. https://doi.org/10.1145/3706599.3719729
2. Lu et al., arXiv:2504.09407, version history and v3 abstract. https://arxiv.org/abs/2504.09407
3. UXAgent reference repository. https://github.com/neuhai/UXAgent
4. CiderMem P1 gate in this repository. https://github.com/ljrseals-dev/flu-game/blob/main/docs/P1-GATE.md
