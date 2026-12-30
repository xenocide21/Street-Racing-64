#!/bin/bash
# The scenes of the third trailer and the finale: scenes.sh NAME [OUT] builds one into OUT/NAME.z64, for rec_live.js, in a folder of its own, so several can be built at once. The buttons that the cards need go in PRESS, see there
C="-DAUTOPILOT -DNO_FILM -DREP=2000 -DCASH=90000"
W="$C -DLIVE_PAINT=2 -DLIVE_NEON=1 -DLIVE_DECAL=1"; H="$C -DRIDE=V_TENSHI -DLIVE_DRESS=HERO"; R="$H"; D="$C -DLIVE_PAINT=7 -DLIVE_NEON=0 -DLIVE_DECAL=2"
case $1 in
morph*) F="$H -DLIVE_PARTS=3 -DLIVE=OUTDOORS -DLIVE_BASE=1 -DSTART_RACE=HWAY_EVENT+16 -DTRAFFIC=0 -DLIVE_ALONE -DMORPH=150 -DSKIP=${1#morph}+0" ;;
show)  F="$H -DLIVE_PARTS=3 -DLIVE=OUTDOORS -DLIVE_BASE=33 -DTRAFFIC=0 -DSHOW=60 -DLIVE_FLARE=.15f -DSPOT=3,150,3.1416 '-DPARKED={V_RAIJIN,1,7.5f,152,3.3f},{V_VIGILANTE,2,-1.6f,153,2.98f}'" ;;
street) F="$H -DLIVE_PARTS=3 -DLIVE=CHASE -DLIVE_BASE=65 -DSTART_RACE=34 -DCOPS_AFTER=0 -DCOPS_EAR=2000 -DCOPS_NOW=5 -DTRAFFIC=6 -DLIVE_PACK=170,120" ;;
hwyrace) F="$H -DLIVE_PARTS=3 -DLIVE=HIGHWAY_CHASE -DLIVE_BASE=97 -DSTART_RACE=HWAY_EVENT+16 -DCOPS_AFTER=0 -DCOPS_EAR=4000 -DCOPS_NOW=5 -DTRAFFIC=8 -DLIVE_PACK=200,150" ;;
chase) F="$R -DLIVE_PARTS=2 -DLIVE=CHASE -DLIVE_BASE=100 -DCOPS_NOW=5 -DTRAFFIC=18 -DSPOT=3,196,3.1416 -DLIVE_PACK=50,150" ;;
hwy)   F="$R -DLIVE_PARTS=3 -DLIVE=HIGHWAY_CHASE -DLIVE_BASE=125 -DSTART_HIGHWAY -DCOPS_NOW=5 -DTRAFFIC=18 -DSPOT=-574,8,-1.505 -DSPEED=40 -DLIVE_PACK=60,180" ;;
fowlhwy) F="$C -DRIDE=V_TENSHI '-DLIVE_DRESS=HERO;extras=1u<<EXTRA_FOWL' -DLIVE_PARTS=3 -DLIVE=HIGHWAY_CHASE -DLIVE_BASE=125 -DSTART_HIGHWAY -DCOPS_NOW=5 -DTRAFFIC=26 -DSPOT=-574,8,-1.505 -DSPEED=40 -DLIVE_PACK=60,180" ;;
ram)   F="$R -DLIVE_PARTS=2 -DLIVE=RAM -DLIVE_BASE=150 -DCOPS_NOW=5 -DCOPS_RAM=1 -DCOP_DAMAGE=5.0f -DTRAFFIC=6 -DSPOT=3,196,3.1416 -DLIVE_PACK=60,210" ;;
derby) F="$C -DRIDE=V_VIGILANTE '-DLIVE_DRESS=r->paint=7;r->decal=4;r->decal_col=4;r->hood=6;r->wide=2;r->rim=2;r->exhaust=5' -DLIVE_PARTS=1 -DLIVE=DERBY -DLIVE_BASE=200 -DSTART_DERBY=.8 -DDAMAGE=.9f" ;;
rally) F="$C -DRIDE=V_ARASHI '-DLIVE_DRESS=r->paint=1;r->decal=16;r->decal_col=8;r->kit=2;r->style=2;r->wide=2;r->wing=7;r->hood=5;r->roof=1;r->rim=3;r->rims=2;r->head=1' -DLIVE_PARTS=2 -DLIVE=RALLY -DLIVE_BASE=220 -DSTART_RACE=313" ;;
cup)   F="$R -DLIVE_PARTS=2 -DLIVE=OUTDOORS -DLIVE_BASE=230 -DSTART_AT=CUP_PLACE" ;;        # PRESS='[[50,2048],[54,0],[130,1],[134,0]]'
pinks) F="$W -DRIDE=V_VIGILANTE -DLIVE_PARTS=3 -DLIVE=OUTDOORS -DLIVE_BASE=230 -DSTART_HIGHWAY -DSPECIAL_AT=SP_SHOWDOWN -DSPOT=-574,8,-1.505" ;;        # PRESS='[[50,2048],[54,0],[130,1],[134,0],[200,1],[204,0],[270,8192],[274,0],[300,512],[304,0],[330,256],[334,0]]'
hide3) F="$R -DLIVE_PARTS=2 -DLIVE=HIDE -DLIVE_BASE=175 -DCOPS_NOW=4 -DTRAFFIC=1 -DSPOT=3.2,120,3.1416 -DSPEED=20 -DLIVE_PACK=20,900 -DLIVE_BACK=42 '-DLIVE_PATH={3,-22,24},{12,-43,14},{44,-45,14},{58,-52,9},{53,-62,5}' -DLIVE_LOST=5.7f -DLIVE_PARADE=10.4f,0,58,17 '-DFIX_A={47.6f,1.0f,-67.4f,52.7f,.7f,-61.8f,.9f,1},{48.4f,.8f,-67.8f,52.7f,.7f,-61.8f,.85f,1}' '-DFIX_B={63,1.3f,-50,20,1.6f,-44.5f,.8f,1},{60,1.3f,-49,20,1.6f,-44.5f,.75f,1}' '-DFIX_C={7.2f,.8f,-57,1.5f,1.0f,-22,.9f,1},{7.2f,.9f,-55,1.0f,1.0f,-22,.85f,1}'" ;;
pits)  F="$D -DRIDE=V_VIGILANTE -DLIVE_PARTS=2 -DLIVE=PITS -DLIVE_PITS -DLIVE_BASE=230 -DSTART_RACE=338 -DSTART_PITS=.3f -DSKIP=1120 '-DFIX_A={-400,1.5f,-312.5f,-410,.8f,-322,.9f,1},{-404,1.2f,-311.5f,-410,.8f,-322,.9f,1}' '-DFIX_B={-397,.7f,-319,-411,.8f,-322,.8f,1},{-399,.9f,-318,-411,.8f,-322,.8f,1}' '-DFIX_C={-425,3.4f,-311,-408,.8f,-322,.9f,1},{-420,2.8f,-310,-408,.8f,-322,.9f,1}'" ;;
hall)  F="$R -DLIVE_PARTS=2 -DLIVE=OUTDOORS -DLIVE_BASE=230 -DSPOT=61.75,26,0 -DSPEED=8 '-DLIVE_PATH={61.75,50,11},{61.75,72,9}' '-DFIX_A={50,1.0f,42,61.7f,6.0f,92,.95f,1},{56,1.4f,52,61.7f,5.5f,92,.95f,1}'" ;;
fowl)  F="$C -DRIDE=V_TENSHI -DLIVE_PARTS=3 -DLIVE=OUTDOORS -DLIVE_BASE=1 -DTRAFFIC=26 -DSPOT=3,196,3.1416 '-DLIVE_DRESS=HERO;extras=1u<<EXTRA_FOWL'" ;;
fowlrun) F="$C -DRIDE=V_TENSHI -DLIVE_PARTS=3 -DLIVE=OUTDOORS -DLIVE_BASE=1 -DTRAFFIC=26 -DSPOT=3,196,3.1416 '-DLIVE_PATH={3,100,17},{3,20,18},{3,-60,19},{3,-160,19}' '-DLIVE_DRESS=HERO;extras=1u<<EXTRA_FOWL'" ;;
takes) F="-DTRAILER" ;;
net?)  V=(V_TENSHI V_GRILLO V_ESTATE V_NORDEN)        # all of one class and tier: only then they are offered the same races
       L=("HERO;" "r->paint=7;r->decal=4;r->decal_col=4;r->hood=6;r->wide=2;r->rim=2;r->rims=2;r->kit=2;r->wing=3;r->neon=6;" "r->paint=9;r->decal=18;r->decal_col=8;r->kit=2;r->style=4;r->wide=2;r->wing=6;r->rim=2;r->neon=2;r->finish=1;" "r->paint=1;r->decal=6;r->decal_col=8;r->kit=2;r->style=2;r->wide=2;r->wing=7;r->hood=5;r->rim=8;r->rims=2;r->neon=1;")
       n=${1#net}; F="-DTRAILER_NET -DNETCHECK -DAUTOPILOT -DCITY_AT=0 -DRIDE=${V[$n]} '-DDRESS=${L[$n]}'" ;;
*) echo "morph show street hwyrace chase hwy ram hide3 derby rally pits hall cup pinks"; exit 1 ;;
esac
O=${2:-$PWD}; W=${WORK:-/tmp/scenes}/$1; mkdir -p "$W"; cd "$(dirname "$0")/../.." && tar cf - --exclude=./.git --exclude=./builds --exclude=./itch --exclude=./manual --exclude="*.z64" . | tar xf - -C "$W" && cd "$W" && rm -rf build/src && make -j2 DEFS="$F" > make.log 2>&1 && cp street_racing_64.z64 "$O/$1.z64" || { grep -m5 "error" make.log; exit 1; }
