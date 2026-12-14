# Provenance and transfer profiles v0.3

## `SC-PROV-0.3` — content-addressed evidence

### Digest

The public profile uses SHA-256 over the exact byte sequence. A conforming implementation MUST reproduce the standard vector:

```text
content: abc
digest: ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
```

It MUST detect that these outputs differ:

```json
{"y":2}
{"y":3}
```

A receipt SHOULD record:

- activity identifier;
- responsible agent identifier;
- software revision;
- input identifiers and digests;
- output identifiers and digests;
- media types;
- byte lengths;
- tool versions;
- review roles; and
- authority scope.

The public vocabulary uses RO-Crate and W3C PROV terms where practical. A receipt MUST keep authority separate from provenance. A valid digest proves content identity, not scientific truth or permission to act.

### Tamper negative control

The required result is:

```text
one-byte output change = DETECTED
```

An implementation that verifies only filenames, timestamps, or unbound metadata is non-conforming.

## `SC-TRANSFER-0.3` — locked synthetic adapter panel

### Canonical projection

Each adapter compiles its source representation into a canonical projection with:

- sorted states;
- sorted actions;
- sorted observations; and
- sorted terminal-failure states.

The canonical representation MUST be deterministic before hashing.

The public synthetic domains are:

```text
physiology
viewer-attention
economics
software
```

Each domain uses the same synthetic semantic projection. Therefore, all four semantic digests MUST be equal.

### Source and semantic locks

A transfer case SHOULD bind both:

1. the digest of the domain adapter source; and
2. the digest of the canonical semantic projection.

A changed source with unchanged semantics is source drift. A changed projection is semantic drift. The public fixture requires semantic drift to be detected when action `probe` is removed.

Required results:

```text
shared semantic digest = true
semantic drift         = DETECTED
authority              = RESEARCH_ONLY
```

### Boundary

This panel proves deterministic adapter conformance on synthetic inputs only. It does not establish that a physiological, behavioural, economic, or software model predicts authentic outcomes in another domain.

Authentic transfer requires:

- predeclared outcomes;
- held-out observations;
- data rights and consent where applicable;
- a simpler comparator;
- independent domain review;
- an expiry rule; and
- separate decision authority.
