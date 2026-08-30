# Contributing

Patches are welcome. Bug reports that include the firmware version from
`xenprobe` and what the LED actually did are worth more than most patches.

## Building and testing

The three modules that carry logic — gestures, LED, settings — are free of the
Pico SDK and compile on the host, so you can test without hardware:

    cc -std=c11 -Wall -Wextra -o t test/test_gesture.c src/gesture.c -Isrc && ./t

CI runs those on every push, then builds the firmware image. Both must pass.

Do not bump the version by hand and do not create tags. The release tag is
derived from `XENPAD_FW_MINOR` in `src/protocol.h`; CI reads the constant and
publishes the `.uf2` itself.

`src/protocol.h` is the single source of truth for anything that crosses the
USB boundary. Changing a wire format there means the host software has to
change with it, so say so in the pull request.

## Licensing of contributions

Read this before sending code — it is short, but it is not boilerplate.

The firmware is GPL-3.0-or-later, and ESSOTEC also sells it under a separate
commercial licence to companies that want to embed it without publishing their
changes. Both halves are only possible while ESSOTEC can license the whole
work, which requires permission covering contributed code too.

So, by opening a pull request you confirm that:

1. You wrote the contribution, or otherwise have the right to submit it under
   these terms, and it is not encumbered by an employer or a third party.
2. You license it under GPL-3.0-or-later — the same terms as the file it lands
   in, or MIT for `src/protocol.h` and `tools/`.
3. You additionally grant ESSOTEC a perpetual, worldwide, non-exclusive,
   irrevocable, royalty-free licence to distribute your contribution under
   other terms, including proprietary ones.

Point 3 is the one that matters, so it deserves a plain answer rather than
silence: it lets ESSOTEC keep selling commercial licences. You keep your
copyright — nothing is assigned, and you may do whatever else you like with
your own code. What you give up is the ability to stop the commercial licence
later.

If that does not suit you, open an issue describing the change instead. A
well-written bug report costs you nothing and is often the faster route.

Add a `Signed-off-by:` line to your commits (`git commit -s`) to record your
agreement. Pull requests without one will be asked for it.
