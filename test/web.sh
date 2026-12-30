#!/bin/bash
# The live site from outside, as a guest. Sends one visual and one message for real: remove them on the dashboard.
cd "$(dirname "$0")/.."; . ./local.env; U=$PARTY_URL; R="--resolve ${U#https://}:443:$PARTY_IP"; J=$(mktemp); c(){ curl -s -m 20 $R -b $J -c $J "$@"; }
want(){ [ "$2" = "$3" ] && echo "ok   $1" || echo "FAIL $1: $2, wanted $3"; }; S='%{http_code}'
host(){ ssh $DEPLOY_HOST "curl -s http://127.0.0.1:8097/$1 ${2:+-H 'Content-Type: application/json' -H 'X-Party: 1' -d '$2'}"; }
want "no secret" "$(c -o /dev/null -w $S $U/)" 403; want "wrong secret" "$(c -o /dev/null -w $S "$U/?k=nope")" 403; want "sending without a cookie" "$(c -o /dev/null -w $S -H 'Content-Type: application/json' -d '{"kind":"m","text":"hello"}' $U/send)" 403
want "status without a cookie" "$(c -o /dev/null -w $S $U/mine)" 403; want "TV feed without its token" "$(c -o /dev/null -w $S -XPOST -d '{}' $U/api/show)" 403
want "dashboard on the public site" "$(c -o /dev/null -w $S $U/state)$(c -o /dev/null -w $S -XPOST $U/do)" 404404; want "dashboard name on the public address" "$(curl -sk -o /dev/null -w '%{size_download}' --resolve $HOST_NAME:443:$PARTY_IP https://$HOST_NAME/)" 0
K=$(host state | jq -r .link); want "right secret" "$(c -o /dev/null -w $S "$K")" 302; want "form" "$(c $U/ | grep -c 'Party Requests')" "$(grep -c 'Party Requests' web/static/form.html)"
want "empty text" "$(c -o /dev/null -w $S -H 'Content-Type: application/json' -d '{"kind":"v","text":" "}' $U/send)" 400; want "wrong kind" "$(c -o /dev/null -w $S -H 'Content-Type: application/json' -d '{"kind":"x","text":"abc"}' $U/send)" 400; want "form post from another site" "$(c -o /dev/null -w $S -d 'kind=m&text=abc' $U/send)" 400
want "visual" "$(c -o /dev/null -w $S -H 'Content-Type: application/json' -d "{\"kind\":\"v\",\"text\":\"${1:-a snowman melting on a radiator}\",\"name\":\"Test <b>\"}" $U/send)" 200; want "second visual too soon" "$(c -o /dev/null -w $S -H 'Content-Type: application/json' -d '{"kind":"v","text":"abc"}' $U/send)" 429
want "message" "$(c -o /dev/null -w $S -H 'Content-Type: application/json' -d '{"kind":"m","text":"Bună! <script>alert(1)</script> ăâîșț"}' $U/send)" 200
t=$SECONDS; l=; while [ $((SECONDS-t)) -lt 100 ]; do s=$(c $U/mine | jq -r '.reqs[]|select(.kind=="v")|.state' | head -1); [ "$s" != "$l" ] && echo "     $((SECONDS-t)) s: $s"; l=$s; [ "$s" = live -o "$s" = failed ] && break; sleep 2; done; want "visual joined the circle" "$s" live
I=$(c $U/mine | jq '.reqs[]|select(.kind=="v")|.id' | head -1); c -o /tmp/preview.webp -w "     preview %{http_code} %{size_download} bytes\n" $U/p/$I.webp; want "preview for strangers" "$(curl -s $R -o /dev/null -w $S $U/p/$I.webp)" 404
T=$(sed -n s/^SHOW_TOKEN=//p link/party.env); curl -s $R -H "Authorization: Bearer $T" -d '{"have":[]}' $U/api/show | jq -c '{qr:(.qr|length), visuals:[.visuals[]|{id,title,by,left,lua:(.lua|length)}], msgs}'; rm $J
