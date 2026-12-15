# ModArena issue maintenance

[UE5 epic list](https://github.com/lommaj/ModArena/issues?q=is%3Aissue%20label%3AModArena%20label%3Aepic) · [Open UE5 stories](https://github.com/lommaj/ModArena/issues?q=is%3Aissue%20is%3Aopen%20label%3AModArena%20label%3Astory)

Keep the private repository’s original Godot issues and history intact. The Unreal project is a separate checkout. The tracker stores acceptance criteria and concise results. Local previews, logs, assets and credentials stay off GitHub.

1. Enter new work in [BACKLOG.md](BACKLOG.md). Use the existing epic for related work. Give a substantial independent discovery its own epic, stable key and testable stories immediately.
2. Run `.\Tools\Backlog.ps1 -All` and `.\Tools\SyncIssues.ps1` to check dependencies and counts. Check the actual results before marking a story verified. Record player approvals separately.
3. Apply with an authenticated repository adapter. The script restricts the repository identity and requires private visibility. It edits managed sections of labeled UE5 issues, preserves text after the end marker and leaves comments alone. Use comments for extra review notes. The local table controls issue titles and state. Reconcile any manual changes before applying.
4. Check the GitHub issue list and native parent links after a run. Resume an interrupted sync with the same command. A parent closes only when all its linked stories have closed.

Example for a shell with an authenticated GitHub CLI. The request script block receives a repository-relative path, method and optional JSON payload.

```powershell
.\Tools\SyncIssues.ps1 -Apply -Request {
    param($Route,$Verb,$Payload)
    $argsForGitHub=@('api',"repos/lommaj/$Route",'--method',$Verb)
    if($null -eq $Payload){$reply=gh @argsForGitHub}
    else{$reply=$Payload | ConvertTo-Json -Depth 10 -Compress | gh @argsForGitHub --input -}
    if($LASTEXITCODE){throw "GitHub request failed for $Route"}
    $reply | ConvertFrom-Json
}
```

The same adapter can use an existing authenticated Git client. Never store tokens in the project.
