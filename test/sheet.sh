#!/bin/bash
# sheet.sh out.png in.png... : a 3-wide contact sheet
o=$1; shift; in=(); fc=""; l=""; s=""; i=0
for f in "$@"; do in+=(-i "$f"); fc+="[$i:v]scale=640:360[s$i];"; s+="[s$i]"; l+="$((i%3*640))_$((i/3*360))|"; i=$((i+1)); done
ffmpeg -v error -y "${in[@]}" -filter_complex "$fc$s xstack=inputs=$i:layout=${l%|}:fill=black" -frames:v 1 "$o"
