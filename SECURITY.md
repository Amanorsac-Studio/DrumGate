# Security

AFD Gate makes no network requests, collects nothing and has no accounts. The rules below come from the Amanorsac Studio Security Standard, AMS-SEC-001.

| Rule | How it applies |
|---|---|
| SEC-1 Validate input | Preset files and host sessions are limited to 256 KB. Every value must be a finite number and is limited to its range. Typed values accept only digits and unit letters. Anything else is refused and nothing changes. |
| SEC-2, SEC-3, SEC-4 | Not applicable. There is no database and no web content. |
| SEC-5 Tracking | None of any kind. |
| SEC-6 Paperwork | The About window links to amanorsac.studio/legal and amanorsac.studio/privacy. |
| SEC-9 Builds | The macOS installer is signed and notarised. The Windows installer is not signed yet. |
| SEC-7 Secrets | None in the source or the build. Signing keys exist only as GitHub organisation secrets. |

Before a release:

- [ ] Integration tests pass, including the damaged preset files
- [ ] No secrets in the repository
- [ ] macOS installer signed, notarised and stapled
- [ ] Windows installer signed

Report a problem to hello@amanorsac.studio.
