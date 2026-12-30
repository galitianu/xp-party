. /w/test/env.sh; printf '[show]\nbench=1\n' > show.ini; timeout 50 wine show.exe 2>/dev/null
grep bench show.log | awk '{t[$4]=t[$4]"  "$5}END{for(k in t)print k,t[k]}'; wineserver -k
