#!/bin/bash
# Privacy scan: looks through the project for anything that must never reach the public GitHub repo. Read-only.
#   bash tools/privacy_scan.sh            (run from the project folder; exit code 0 = clean, 1 = something found)
# Claude runs this before every zip; run it yourself before a push if you like (needs bash: Git Bash or the Linux Dell).
# The patterns are built from pieces so this file does not itself contain the values it hunts for.
cd "$(dirname "${BASH_SOURCE[0]}")/.." || exit 2
a1="pgadmin"; a2="_admin"; j1="jack"; j2="m"; p1="JM"; p2="PL"
hard=(
  '192\.168\.'                                                      # private office/home network addresses
  '\b100\.(6[4-9]|[7-9][0-9]|1[01][0-9]|12[0-7])\.[0-9]{1,3}\.[0-9]{1,3}\b'   # Tailscale addresses
  "${a1}${a2}"                                                      # the real database administrator login
  "${j1}${j2}[@-]|C:.Users.${j1}${j2}"                              # a real Linux or Windows login, in an address or a path
  "${p1}${p2}-|jmpl"                                                # real PC names
  'BEGIN [A-Z ]*PRIVATE KEY'                                        # private keys
  '"client_secret" *: *"[^"]{6,}'                                   # a real Google client secret
  'password *= *"[^"$][^"]{3,}"'                                    # a password written into code or a script
)
fail=0
for pat in "${hard[@]}"; do
  # allowed: the generic Tailscale range written as a range, and the made-up password used by the unit tests
  hits="$(grep -rInEi --exclude-dir=.git --exclude=doctest.h --exclude=privacy_scan.sh -e "$pat" . 2>/dev/null | grep -v -e '100\.64\.0\.0/10' -e 'tests/test_pg_client\.cpp' -e 'tests/test_db_connection_file\.cpp' -e 'src/data/DbConnectionFile\.h' | head -5)"
  if [ -n "$hits" ]; then echo "FOUND ($pat):"; echo "$hits" | cut -c1-160; fail=1; fi
done
bad="$(find . -not -path './.git/*' -type f \( -name '*.fbd' -o -name 'names.txt' -o -name 'emails.txt' -o -name 'settings.txt' -o -name 'client_secret*' -o -name '*.pfx' -o -name '*.pem' -o -name 'scrub_*' -o -name 'libpq*.dll' -o -name 'fbm_loader' \) | head)"
if [ -n "$bad" ]; then echo "FOUND files that must not be in the project:"; echo "$bad"; fail=1; fi
echo "--- to review by eye (email addresses that are not obvious test values):"
grep -rInoE --exclude-dir=.git --exclude=doctest.h '[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[a-z]{2,}' . 2>/dev/null \
  | grep -viE '@(example\.|evil\.com|x\.com|y\.com|z\.com|a\.com|b\.com|c\.com|abc\.com|anc\.|supplier|test|domain|mail\.com|types)|noreply|users\.noreply' | head -8
[ $fail -eq 0 ] && echo "PRIVACY SCAN: clean" || echo "PRIVACY SCAN: FOUND PROBLEMS (see above)"
exit $fail
