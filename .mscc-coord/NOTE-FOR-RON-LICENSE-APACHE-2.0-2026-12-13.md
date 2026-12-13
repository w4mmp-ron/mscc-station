# Note for Ron: open-source license for multus-mscc (Apache 2.0)

**From:** Stew (N8VET), Multus SDR, LLC
**Date:** 2026-12-13
**Reply needed:** yes, one line (see the end)

## What I am doing

I am adding an Apache License 2.0 `LICENSE` file at the root of
N8VET/multus-mscc, with **Multus SDR, LLC** as the copyright owner.

## Why

- The Multus PSoC firmware has carried the Apache License 2.0 for about
  10 years (the `LICENSE` files in each firmware tree). The MSCC software
  (client, servers, scripts, docs) has never had a license file in either
  repo: not in multus-mscc and not in mscc-station.
- A friend wants to port MSCC-AV to macOS. A license file at the root
  makes it clear to him, and to anyone else, that they may use, change
  and share the code, with credit to Multus SDR kept on every copy.
- One license across the whole product line: firmware and MSCC software
  both under Apache 2.0.

## What Apache 2.0 means in plain words

- Anyone may use, copy, change and share the code, including in their
  own products, at no charge.
- They must keep the copyright and license notices, include a copy of
  the license, and mark the files they changed.
- No warranty: the code is provided as is.
- It does not grant any rights to the Multus SDR name or product names.
- Bundled outside libraries (PortAudio, Opus, RADE / FreeDV, oboe) keep
  their own license files unchanged.

## What I need from you

Much of the MSCC code is your work, and I want your OK on record before
the license goes on. Please answer with one line, either in a reply file
in `.mscc-coord/` (for example
`REPLY-FROM-RON-LICENSE-APACHE-2.0-2026-12-13.md`) or by email:

> I agree that my contributions to MSCC (multus-mscc and mscc-station)
> are licensed under the Apache License 2.0, with Multus SDR, LLC as
> the copyright owner of the project.
> - Ron (W4MMP), <date>

If you have any concerns or want different wording, tell me and we will
sort it out before anything is published.

Thanks, Ron.

73,
Stew
