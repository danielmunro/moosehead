# Account review findings

Findings from the review of PR #36:

1. **Signup pre-hijacking — fixed.** A signup could choose a password before another connection verified the email, allowing an attacker to supply the eventual account password. Verify the email first, bind the verified session to its connection, and only then accept a password.
2. **Character rename breaks ownership — fixed.** Renaming a claimed character now updates its account association, rejects reserved names, and records the operation so interrupted renames can be recovered.
3. **Password recovery leaves existing sessions authenticated — deferred.** A session authenticated before a password reset can continue using the account. Invalidate or reauthenticate outstanding account sessions after a successful reset.
4. **Character deletion leaves a stale reservation — fixed.** Confirmed deletion removes the player file and its account association. A pending deletion record allows interrupted updates to complete on restart.
