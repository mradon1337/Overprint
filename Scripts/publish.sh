#!/bin/bash
# Scripts/publish.sh [tag "opis"]: sends main to the PUBLIC GitHub repository, without files that belong to Epic Games.
# The local repository keeps them (the game needs them). The filtered history is built in Saved/PubGit; the same input always gives the same
# commits, so every later push is a normal fast-forward. DRY=1 builds and checks only.
set -e
ROOT=/d/Overprint; PUB=$ROOT/Saved/PubGit; URL=https://github.com/mradon1337/Overprint.git
EPIC="Content/Characters/Mannequins Content/Weapons/Pistol Content/Weapons/Rifle Content/LevelPrototyping Content/Characters/Team Scripts/manny_data.json"   # Team: our armour, but the body under it is the simplified Epic mannequin
if [ -n "$1" ] && ! git -C $ROOT rev-parse -q --verify "refs/tags/$1" >/dev/null; then git -C $ROOT tag -a "$1" main -m "${2:-$1}"; fi
[ -d $PUB ] || git init -q --bare $PUB
git -C $PUB fetch -q --force $ROOT +main:refs/heads/main '+refs/tags/v*:refs/tags/v*'
cd $PUB
export FILTER_BRANCH_SQUELCH_WARNING=1
git filter-branch -f --index-filter "git rm -rq --cached --ignore-unmatch $EPIC" --tag-name-filter cat -- main $(git tag -l 'v*') > $ROOT/Saved/publish.log 2>&1
# check the whole history before anything leaves the computer
BAD=$(git log main $(git tag -l 'v*') --format= --name-only | sort -u | grep -E "^($(echo $EPIC | tr ' ' '|'))(/|$)" | wc -l)
SEC=$(git log main --format= --name-only | sort -u | grep -ciE "\.env$|credential|\.pem$|\.pfx$|\.key$|GameUserSettings" || true)
# allow-list (Scripts/publish_lista.txt, on top of the deny-list above): every file of the history to be sent must be covered by it
LISTA=$(cd "$ROOT" && pwd)/Scripts/publish_lista.txt
[ -s "$LISTA" ] || { echo "STOP: no $LISTA, nothing sent"; exit 1; }
OUTSIDE=$(git -c core.quotepath=false log main $(git tag -l 'v*') --format= --name-only | sort -u | awk 'NR==FNR { sub(/\r$/, ""); if ($0 != "" && substr($0,1,1) != "#") a[$0]=1; next }
  $0 != "" { ok = ($0 in a); for (k in a) if (substr(k, length(k)) == "/" && index($0, k) == 1) ok = 1; if (!ok) print }' "$LISTA" -)
NOUT=$(printf '%s' "$OUTSIDE" | grep -c . || true)
echo "epic files in history: $BAD, suspicious files: $SEC, outside the allow-list: $NOUT, commits: $(git rev-list --count main)"
[ "$NOUT" = 0 ] || printf '%s\n' "$OUTSIDE" | head -20
[ "$BAD" = 0 ] && [ "$SEC" = 0 ] && [ "$NOUT" = 0 ] || { echo "STOP: nothing sent"; exit 1; }
[ -n "$DRY" ] && exit 0
git push $URL main --tags
