# Authenticate by releasing a stored Windows credential on a face match

For the POC we log the user in via **password replay**: the Face Auth Service holds a single hardcoded local-admin user's username + password and returns them to the Credential Provider on a successful match, which serializes a `KERB_INTERACTIVE_UNLOCK_LOGON`. We chose this over Windows Hello / NGC (which would mean re-implementing Hello) and over smartcard/cert logon (a CCCD carries no Windows logon certificate).

## Consequences

- The face match is the **entire security boundary** — the stored password is a deliberate POC simplification, **not production-safe**.
- Until liveness is added, a printed photo or phone screen would pass.
- In the current walking-skeleton build the service captures a **real** camera frame but returns a **random** ok/fail verdict — there is no matching and no real authentication yet.
