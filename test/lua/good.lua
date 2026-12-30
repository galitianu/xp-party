-- title: Lava lamp
local b={} for i=1,9 do b[i]={rnd(240,400),rnd(60,300),rnd(20,50),rnd(1,3)} end
function draw()
 feedback(1.01,0.005,0.9)
 glow() for i,q in ipairs(b) do local y=180+140*math.sin(t*q[4]*0.4+i); for k=4,1,-1 do alpha(0.3) circle(q[1]+20*math.sin(t+i),y,q[3]*(0.4+k*0.2)*(1+0.5*bass),hsv(0.02+i*0.01+beat/64,0.9,0.7)) end end
 glow(false) alpha(1) text("LAVA",320,300,40+20*bass,0xffffff,"center") icon(1,60,60,48) flag(560,60,80)
end
