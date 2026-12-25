# both test sets at the same time: tests/both.sh       (paths of this project folder)
cd "$(dirname "$0")/.."; R=/c/LEGO-Claude/switch-sports-decomp; O=$R/local-only/map-selector-test
python -I tests/run.py $O/mods $R/local-only/game/romfs $O/b $R/switch-sports-mods courts > $O/b.txt 2>&1 & python -I tests/run.py $R/switch-sports-mods/mods $R/local-only/game/romfs $O/a $R/switch-sports-mods > $O/a.txt 2>&1 & wait
echo "=== ELSA"; grep -n -i -E 'WRONG|passed|error|exit' $O/a.txt | cut -c1-200 | head; echo "=== courts"; grep -v -E '^\w+\.cpp$' $O/b.txt | cut -c1-260 | head -${1:-45}
