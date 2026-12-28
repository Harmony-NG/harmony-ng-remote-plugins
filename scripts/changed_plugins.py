#!/usr/bin/env python3
"""Which remote plugins does a change need built, tested, and packed? Job "changes" of release.yml.

Usage: changed_plugins.py          prints the outputs of the job (NAME=value lines):
  plugins  "all", or the ids of the plugins with a space between them, or nothing
  apps     "all", or the ids of the apps to build/host-test with a space between them, or nothing
  code     "false" when only Markdown or repository.json(.sig) changed: nothing has to run
  pack     "true" when there is at least one plugin to pack

A file under themes/<id>/ or apps/<id>/ selects that plugin. Everything else (sdk/, scripts/,
tests/, .github/, or anything this script does not know) selects all of them, and so does every
doubt: running too much is safe, skipping a check is not. Reasons go to stderr.
Run in a checkout with fetch-depth: 0; tests/test_changed_plugins.py tests it.
"""
import json
import os
import re
import subprocess
import sys

IGNORED = re.compile(r'(?:^|/)[^/]*\.md$|^repository\.json(?:\.sig)?$')


class Everything(Exception):
    """The reason why every plugin is needed."""


def git(*args: str) -> str:
    run = subprocess.run(['git', *args], stdout=subprocess.PIPE, text=True)
    if run.returncode:
        raise Everything(f'git {" ".join(args)} failed')
    return run.stdout


def base_commit(env: dict[str, str]) -> str:
    """What the change is compared with. On main that is the last commit whose run succeeded,
    not the one before the push: its run may have failed or been replaced by this one."""
    event, ref = env.get('GITHUB_EVENT_NAME', ''), env.get('GITHUB_REF', '')
    if event == 'pull_request':
        # the checkout is the merge commit of the pull request: its first parent is the base branch
        if len(git('rev-list', '--parents', '-n', '1', 'HEAD').split()) != 3:
            raise Everything('the checkout is not the merge of the pull request')
        return git('rev-parse', 'HEAD^1').strip()
    if event == 'push' and ref == 'refs/heads/main':
        run = subprocess.run(
            ['gh', 'run', 'list', '--repo', env['GITHUB_REPOSITORY'], '--workflow', 'release.yml',
             '--event', 'push', '--branch', 'main', '--status', 'success', '--limit', '1',
             '--json', 'headSha', '--jq', '.[0].headSha // ""'],
            stdout=subprocess.PIPE, text=True,
        )
        if run.returncode or not re.fullmatch(r'[0-9a-f]{40}', run.stdout.strip()):
            raise Everything('no earlier run on main that succeeded')
        return run.stdout.strip()
    raise Everything(f'event {event or "?"} on {ref or "?"}')


def list_plugins() -> dict[str, str]:
    """{plugin_id: 'themes' | 'apps'} from tracked manifest.json files."""
    out: dict[str, str] = {}
    raw = git('ls-files', '-z', '--', 'themes/*/manifest.json', 'apps/*/manifest.json')
    for f in raw.split('\0'):
        parts = f.split('/')
        if len(parts) == 3 and parts[0] in ('themes', 'apps'):
            out[parts[1]] = parts[0]
    return out


def select(base: str) -> tuple[set[str] | None, set[str] | None, bool]:
    """Return (picked_plugins_or_None_for_all, picked_apps_or_None_for_all, code)."""
    raw = git('diff', '--no-renames', '--name-only', '-z', base, 'HEAD')
    files = [f for f in raw.split('\0') if f]
    if not files:
        raise Everything(f'no changed files since {base}')
    files = [f for f in files if not IGNORED.search(f)]
    if not files:
        return set(), set(), False
    plugins = list_plugins()
    picked: set[str] = set()
    for f in files:
        parts = f.split('/')
        if len(parts) >= 3 and parts[0] in ('themes', 'apps') and plugins.get(parts[1]) == parts[0]:
            picked.add(parts[1])
        else:
            raise Everything(f'{f} changed')
    apps = {p for p in picked if plugins[p] == 'apps'}
    return picked, apps, True


def main() -> None:
    try:
        base = base_commit(os.environ)
        print(f'compared with {base}', file=sys.stderr)
        picked, apps, code = select(base)
    except Everything as why:
        print(f'{why}: everything runs', file=sys.stderr)
        picked, apps, code = None, None, True
    names = 'all' if picked is None else ' '.join(sorted(picked))
    app_names = 'all' if apps is None else ' '.join(sorted(apps))
    print(f'plugins={names}')
    print(f'apps={app_names}')
    print(f'code={json.dumps(code)}')
    print(f'pack={json.dumps(bool(names))}')


if __name__ == '__main__':
    main()
