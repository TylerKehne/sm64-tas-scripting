#!/usr/bin/env python3
"""Checks that the documentation review hook fires when it should (AGENTS.md, "Documentation
must match the repository").

It sends .claude/hooks/doc-review.py the events Claude Code sends it, in throwaway git
repositories under the temp directory, and checks what it does at each stop. The cases: a
change made before a background task's notification arrives, a user's edit between turns,
an interrupted turn, an interrupted review, a turn that changed only documentation, a
framework header, a state written before the turn flag, no state at all, and `check` run
by hand. Usage:
    python .claude/hooks/doc-review-test.py [<hook.py>]
Exits 1 if any check fails. It needs git and Python, like the hook.
"""

import json
import os
import shutil
import subprocess
import sys
import tempfile
import uuid

HOOK = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else
                       os.path.join(os.path.dirname(os.path.abspath(__file__)), "doc-review.py"))
WORK = tempfile.mkdtemp(prefix="doc-review-test-")
STATE_DIR = os.path.join(tempfile.gettempdir(), "tasfw-doc-review")
SESSIONS = []
RESULTS = []


def git(repo, *args):
    subprocess.run(["git", "-c", "user.name=test", "-c", "user.email=test@example.invalid", *args],
                   cwd=repo, check=True, capture_output=True)


def write(repo, rel, text):
    with open(os.path.join(repo, rel), "w", encoding="utf-8") as f:
        f.write(text)


def new_repo(name):
    repo = os.path.join(WORK, name)
    os.makedirs(os.path.join(repo, "tasfw-core", "inc", "tasfw"))
    write(repo, "a.txt", "one")
    write(repo, "README.md", "doc")
    git(repo, "init", "-q")
    git(repo, "add", "-A")
    git(repo, "commit", "-q", "-m", "start")
    return repo


def new_session():
    sid = "doc-review-test-" + uuid.uuid4().hex[:8]
    SESSIONS.append(sid)
    return sid


def hook(repo, sid, mode, **extra):
    """One event, as Claude Code sends it: the mode as settings.json passes it, the JSON on stdin."""
    data = {"session_id": sid, "cwd": repo,
            "hook_event_name": "Stop" if mode == "stop" else "UserPromptSubmit", **extra}
    env = dict(os.environ)
    env.pop("CLAUDE_CODE_SESSION_ID", None)
    out = subprocess.run([sys.executable, HOOK, mode], input=json.dumps(data), text=True,
                         capture_output=True, env=env)
    if out.stderr:
        print("    stderr:", out.stderr.strip())
    return json.loads(out.stdout) if out.stdout.strip() else {}


def prompt(repo, sid, text="a prompt"):
    hook(repo, sid, "baseline", prompt=text)


def notification(repo, sid):
    hook(repo, sid, "baseline", prompt="<task-notification>...</task-notification>")


def stop(repo, sid, after_review=False):
    return hook(repo, sid, "stop", stop_hook_active=after_review)


def blocks(reply):
    return reply.get("decision") == "block"


def expect(name, got, want):
    RESULTS.append(got == want)
    print(f"  {'ok  ' if got == want else 'FAIL'} {name}: got {got}, want {want}")


def notification_during_the_turn():
    repo, sid = new_repo("notification"), new_session()
    prompt(repo, sid)
    write(repo, "a.txt", "two")
    notification(repo, sid)
    reply = stop(repo, sid)
    expect("a change made before a task notification is reviewed", blocks(reply), True)
    expect("and named", "modified: a.txt" in reply.get("reason", ""), True)
    expect("the stop after the review ends the turn", blocks(stop(repo, sid, after_review=True)), False)
    prompt(repo, sid, "the next prompt")
    expect("a turn with no change ends", blocks(stop(repo, sid)), False)


def user_edit_between_turns():
    repo, sid = new_repo("between"), new_session()
    prompt(repo, sid)
    stop(repo, sid)
    write(repo, "a.txt", "edited by the user between turns")
    prompt(repo, sid, "the next prompt")
    expect("a user's edit between turns is not flagged", blocks(stop(repo, sid)), False)


def interrupted_turn():
    repo, sid = new_repo("interrupted"), new_session()
    prompt(repo, sid)
    write(repo, "a.txt", "two")
    prompt(repo, sid, "the next prompt")  # the turn was interrupted: it had no stop
    expect("an interrupted turn's change is reviewed at the next stop", blocks(stop(repo, sid)), True)


def interrupted_review():
    repo, sid = new_repo("interrupted-review"), new_session()
    prompt(repo, sid)
    write(repo, "a.txt", "two")
    expect("a change is flagged", blocks(stop(repo, sid)), True)
    prompt(repo, sid, "the next prompt")  # the review was interrupted: no stop after it
    expect("an interrupted review is asked for again", blocks(stop(repo, sid)), True)


def documentation_only():
    repo, sid = new_repo("documentation"), new_session()
    prompt(repo, sid)
    write(repo, "README.md", "doc changed")
    expect("a turn that changed only documentation ends", blocks(stop(repo, sid)), False)


def framework_header():
    repo, sid = new_repo("framework"), new_session()
    prompt(repo, sid)
    write(repo, "tasfw-core/inc/tasfw/X.hpp", "// new")
    reply = stop(repo, sid)
    expect("a new framework header is flagged with hard rule 10",
           blocks(reply) and "hard rule 10" in reply.get("reason", ""), True)


def state_from_before_the_flag():
    repo, sid = new_repo("old-state"), new_session()
    prompt(repo, sid)
    path = os.path.join(STATE_DIR, sid + ".json")
    with open(path, encoding="utf-8") as f:
        state = json.load(f)
    state.pop("open", None)
    state["pending"] = {}
    with open(path, "w", encoding="utf-8") as f:
        json.dump(state, f)
    write(repo, "a.txt", "two")
    notification(repo, sid)
    expect("a state written before the turn flag keeps its baseline", blocks(stop(repo, sid)), True)


def no_state():
    repo, sid = new_repo("no-state"), new_session()
    write(repo, "a.txt", "two")
    reply = stop(repo, sid)
    expect("a stop with no baseline is let through, with a message",
           (blocks(reply), "no baseline" in reply.get("systemMessage", "")), (False, True))


def check_by_hand():
    repo, sid = new_repo("check"), new_session()
    prompt(repo, sid)
    write(repo, "a.txt", "two")
    out = subprocess.run([sys.executable, HOOK, "check"], cwd=repo, text=True, capture_output=True,
                         env=dict(os.environ, CLAUDE_CODE_SESSION_ID=sid), stdin=subprocess.DEVNULL)
    expect("check by hand compares with its session's baseline",
           (sid in out.stdout, "modified: a.txt" in out.stdout), (True, True))


CASES = (notification_during_the_turn, user_edit_between_turns, interrupted_turn,
         interrupted_review, documentation_only, framework_header, state_from_before_the_flag,
         no_state, check_by_hand)

try:
    for case in CASES:
        print(case.__name__.replace("_", " "))
        case()
finally:
    for sid in SESSIONS:
        for suffix in (".json", ".json.tmp"):
            try:
                os.remove(os.path.join(STATE_DIR, sid + suffix))
            except OSError:
                pass
    shutil.rmtree(WORK, ignore_errors=True)

print(f"{sum(RESULTS)} of {len(RESULTS)} checks passed")
sys.exit(0 if all(RESULTS) else 1)
