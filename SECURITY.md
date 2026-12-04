# Security

## Reporting a problem

Please **don't** open a public issue for a security problem. Report it privately through [GitHub security advisories](https://github.com/icdmkg2/opal-desktop/security/advisories/new) and include the steps to reproduce it. You'll get a reply as soon as possible.

Problems in Telegram's servers or protocol belong to Telegram: see [Telegram's bug bounty](https://core.telegram.org/bug-bounty).

## Supported versions

Only the latest release gets fixes. Opal checks for updates on its own, see *Opal Preferences → Other*.

## What Opal sends where

- **Telegram:** everything chat-related, through the same MTProto code as Telegram Desktop.
- **GitHub** (`api.github.com`, release downloads): the update check, with no account or device data.
- **open.er-api.com:** public exchange rates for the currency converter, only when it is on.

Installer downloads are checked against the SHA-256 digest that GitHub publishes for each release file.
