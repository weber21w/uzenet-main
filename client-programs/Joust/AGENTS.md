# Uzebox packaging preference

Always distribute a single padded `.uze` containing its concatenated asset/data
payload, using packrom's `dependency=` support. Never require separate runtime
data files on the SD card. Intermediate build files are fine; deployment and
final download instructions must require only the `.uze`.

# Joust continuation instructions

Read `HANDOFF.md` before making changes. The current local build is 171;
published build is 147. This is the authoritative Joust project, formerly
`C:\uzenet-master\client-programs\Joust`, not the older Uzebox demo checkout.

The final production build must use standalone assembly for the game and its
private kernel, with no compiled C implementations. Convert
production C in bounded, verified steps; retain behavioral C as noncompiled
reference notes under `docs/reference/`. Optimize worst-case frame/tick costs.
Preserve 60 Hz video, 62 RAM tiles and the 176-byte stack reserve; use an explicit
16-byte guard in emulator tests. Do not alter shared firmware or shared kernel.
Do not publish unless the user requests it. See the handoff for build, test,
Linux transfer, evidence and remaining-work details.

Use the user's current CUEX emulator from https://github.com/weber21w/cuzebox-ex
for all emulator development and verification. The shared source checkout is
`/home/datastream/dev/cuzebox-ex`. Use the isolated Joust test build at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl` for current tests;
its commit and executable hash are recorded in build-171 evidence. Check the
remote HEAD on continuation and refresh this isolated build if needed. Build
with `FLAG_OPENSSL=1` for authenticated Room/Identity tests. Do not rebuild the
shared executable for Joust tests; other work can change its flags independently.

<!-- BEGIN AWS Agent Toolkit rules -->
# AWS Guidance

- Where these AWS rules conflict with the project's own instructions, the project's instructions take precedence.
- Prefer the AWS MCP Server for AWS interactions; if unavailable, use the AWS CLI directly.
- Before starting a task, check whether a relevant AWS skill is available. Load it with `retrieve_skill` and prefer its guidance.
- Verify uncertain AWS details against documentation rather than guessing; state uncertainty when unconfirmed.
- Prefer AWS CDK or CloudFormation when creating infrastructure and follow AWS Well-Architected principles.
- Do not use em dashes in AWS resource names or descriptions.

## Secret Safety

- MUST load the `aws-secrets-manager` skill first for any secret, credential, API key, token, or password task.
- MUST NOT call `secretsmanager get-secret-value` or `batch-get-secret-value`, or hit the Secrets Manager Agent daemon directly.
- MUST use `{{resolve:secretsmanager:secret-id:SecretString:json-key}}` with `asm-exec` so the secret resolves at runtime without entering context.
<!-- END AWS Agent Toolkit rules -->
