#!/bin/bash
# scene_pc.sh NAME OUT GAME.PACK : builds a scene of scenes.sh as the version for computers, into OUT/NAME/dist.
# EMSDK, LIBDRAGON and TINY3D as for web/build.js; GAME.PACK is the one of a released version.
R=$(cd "$(dirname "$0")/../.." && pwd); O=$2/$1; mkdir -p $O
F=$(bash $R/tools/trailer/flags.sh $1) || exit 1
rm -f $O/o/main.o; eval "A=($F)"; D=(); for a in "${A[@]}"; do D+=(--define "${a#-D}"); done
node $R/web/build.js --pc --release --out $O "${D[@]}" > $O/log 2>&1 || { tail -20 $O/log; exit 1; }
cp "$3" $O/dist/game.pack; echo $1 ok
