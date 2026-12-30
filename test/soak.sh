. /w/test/env.sh; printf '[show]\nsoak=1\n' > show.ini
wine show.exe 2>/dev/null & p=$!; sleep 55; kill -0 $p && echo "ok   alive"; ps -o rss= -C show.exe 2>/dev/null; n=$(grep -cE 'act|scene' show.log)
echo "$n changes"; grep -E 'CRASH|flood|slow' show.log; grep -E 'act|scene' show.log | awk '{g=$(NF-2); k=int((NR-1)/20); if(!(k in m)||g<m[k])m[k]=g; if(g>x[k])x[k]=g; n=k} END{for(i=0;i<=n;i++) print "changes",i*20+1"+","lowest free gdi slot",m[i],"highest",x[i]}'; wineserver -k
