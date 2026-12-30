. /w/test/env.sh; rm bad.exe
wine launcher.exe 2>/dev/null &
until_log ' started' 1 20 "starts the show"; sleep 2
wine taskkill /f /im show.exe >/dev/null 2>&1; until_log ' started' 2 10 "restarts after a crash"; sleep 2
cp /w/build/show.exe show.up && mv show.up show.new.exe; until_log 'new build in place' 1 10 "swaps in a new build"; until_log ' started' 3 10 "starts the new build"; sleep 2
cp /w/build/bad.exe show.up && mv show.up show.new.exe; until_log 'back to the previous' 1 20 "rolls back a broken build"; sleep 3
cmp -s show.exe /w/build/show.exe && echo "ok   good build is back" || echo "FAIL good build is back"
touch stop.txt; until_log 'stopped by stop.txt' 1 10 "stop.txt stops it"; n=$(grep -c ' started' launcher.log); rm stop.txt; until_log ' started' $((n+1)) 10 "resumes"
wineserver -k
