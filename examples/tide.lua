-- 80 x 24 cells, origin at the top left. All levels are between 0 and 1.
function draw(t, cpu, ram, audio)
    for x = 0, 79 do
        for line = 0, 3 do
            local y = 11 + (3 + 3*audio + 4*cpu) * math.sin(x/8 + t + line/3)
            put(x, math.floor(y + line), line == 0 and "*" or ".")
        end
    end
    put(32, 3, "T I D E   /   01")
end
