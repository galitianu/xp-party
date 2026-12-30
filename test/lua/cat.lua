-- title: Cat DJ
local sparks = {}
for i = 1, 28 do
  sparks[i] = {rnd(0, 640), rnd(0, 360), rnd(0.5, 1), rnd(1, 4)}
end

function draw()
  cls(0x08051A)
  local sw = 0.5 + 0.5 * math.sin(t * 0.8)
  for i = 0, 7 do
    local c = hsv((i / 8 + t * 0.025) % 1, 0.8, 0.12 + bass * 0.08)
    rect(i * 80, 0, 80, 360, c)
  end

  glow(true)
  for i = 1, 7 do
    local x = i * 92 - 42 + math.sin(t * 1.4 + i) * 28
    alpha(0.16 + 0.12 * treb)
    poly({x, 0, x + 24, 0, x + 150, 360, x + 75, 360}, hsv((i / 7 + t * 0.06) % 1, 0.9, 0.8))
  end
  alpha(1)
  for i, p in ipairs(sparks) do
    p[2] = p[2] - (18 + 45 * treb) * dt
    if p[2] < -5 then p[1], p[2] = rnd(0, 640), 365 end
    circle(p[1] + math.sin(t * 2 + i) * 8, p[2], p[4], hsv((i / 28 + t * 0.1) % 1, 0.8, 1))
  end
  glow(false)

  local bob = math.sin(t * 5) * (4 + 8 * pulse)
  local headY = 143 + bob
  local earWig = math.sin(t * 4) * 5
  local turn = math.sin(t * 1.5) * 7
  local cx = 320 + turn

  -- Tail and body
  line(cx + 45, 240 + bob, cx + 88, 220 + bob + math.sin(t * 4) * 12, 0xD97A33, 14)
  circle(cx + 91, 220 + bob + math.sin(t * 4) * 12, 10, 0xF5A44D)
  ellipse = nil
  circle(cx, 247 + bob, 66, 0xD97A33)
  circle(cx - 3, 244 + bob, 48, 0xF5A44D)
  circle(cx - 15, 250 + bob, 24, 0xFFE0A0)
  circle(cx + 18, 250 + bob, 24, 0xFFE0A0)

  -- Ears and head
  tri(cx - 48, headY - 38, cx - 62 - earWig, headY - 100, cx - 12, headY - 68, 0xD97A33)
  tri(cx + 48, headY - 38, cx + 62 + earWig, headY - 100, cx + 12, headY - 68, 0xD97A33)
  tri(cx - 45, headY - 54, cx - 54 - earWig, headY - 84, cx - 24, headY - 65, 0xFFB0A0)
  tri(cx + 45, headY - 54, cx + 54 + earWig, headY - 84, cx + 24, headY - 65, 0xFFB0A0)
  circle(cx, headY, 62, 0xD97A33)
  circle(cx - 22, headY + 27, 24, 0xF5A44D)
  circle(cx + 22, headY + 27, 24, 0xF5A44D)

  -- Sunglasses
  rect(cx - 48, headY - 12, 44, 28, 0x101327)
  rect(cx + 4, headY - 12, 44, 28, 0x101327)
  line(cx - 4, headY - 2, cx + 4, headY - 2, 0xFFE35A, 5)
  line(cx - 42, headY - 9, cx - 14, headY - 9, 0x47DFFF, 3)
  line(cx + 10, headY - 9, cx + 38, headY - 9, 0xFF53C8, 3)
  circle(cx, headY + 23, 5, 0x583128)
  line(cx, headY + 28, cx - 8, headY + 34, 0x583128, 2)
  line(cx, headY + 34, cx + 8, headY + 34, 0x583128, 2)
  line(cx - 54, headY + 28, cx - 74, headY + 24, 0xFFE9C0, 2)
  line(cx + 54, headY + 28, cx + 74, headY + 24, 0xFFE9C0, 2)

  -- Headphones
  ring(cx, headY - 5, 70, 7, 0x45E6FF)
  rect(cx - 75, headY - 5, 15, 36, 0xFF49C7)
  rect(cx + 60, headY - 5, 15, 36, 0xFF49C7)
  circle(cx - 68, headY + 13, 5, 0xFFE35A)
  circle(cx + 68, headY + 13, 5, 0xFFE35A)

  -- Turntables
  local spin = t * (2 + bass * 2)
  rect(90, 275, 460, 58, 0x151C3B)
  rect(100, 281, 190, 46, 0x29365C)
  rect(350, 281, 190, 46, 0x29365C)
  circle(190, 303, 22, 0x101327)
  circle(190, 303, 16, 0x6B77A1)
  circle(190, 303, 4, 0xFF49C7)
  circle(450, 303, 22, 0x101327)
  circle(450, 303, 16, 0x6B77A1)
  circle(450, 303, 4, 0x45E6FF)
  line(190, 303, 190 + 15 * math.cos(spin), 303 + 15 * math.sin(spin), 0xFFFFFF, 2)
  line(450, 303, 450 + 15 * math.cos(-spin), 303 + 15 * math.sin(-spin), 0xFFFFFF, 2)
  for i = 1, 8 do
    local h = band[i] or 0
    rect(300 + i * 5, 320 - h * 24, 3, h * 24, hsv(i / 8, 0.9, 1))
  end

  text("FELINE FREQUENCIES", 320, 24, 24, 0xFFE35A, "center")
  text("MEOW MIX", 320, 340, 12, 0x45E6FF, "center")
end
