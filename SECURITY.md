# Security

## Report a problem

Please do not open a public issue. Use [this private form](https://github.com/KwaminaWhyte/homeport/security/advisories/new). Say what you did, what happened, and which version of macOS and which commit you used. Do not attach games.

Only the newest `main` gets fixes.

## What to expect of a converted game

A converted game is **not** in a sandbox. The pointers of a 32-bit game can only reach a private block of memory; those of a 64-bit game can reach the whole of its own process. The Windows calls a game makes can open your files and use the network, as any Mac app can. Homeport also runs the new app once while making it, to take its picture. Only convert programs you trust.

Homeport reads the files you drop in and never runs the Windows program itself. A crash or worse from a crafted `.exe`, `.zip`, picture or sound counts as a security problem, and we want to hear about it.
