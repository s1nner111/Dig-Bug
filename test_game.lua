local Game = dofile("game.lua")
local function equal(actual, expected)
    assert(actual == expected, tostring(actual) .. " ~= " .. tostring(expected))
end
local rows = {"#######", "#@.*.E#", "#..#..#", "#######"}
local g = Game.new(rows)
equal(g.total, 1)
equal(Game.move(g, "w"), false)
equal(g.moves, 0)
equal(Game.move(g, "d"), true)
equal(g.cells[2][3], " ")
equal(Game.move(g, "d"), true)
equal(g.collected, 1)
Game.move(g, "a"); Game.move(g, "d")
equal(g.collected, 1)
Game.move(g, "d"); Game.move(g, "d")
equal(g.won, true)
equal(Game.move(g, "a"), false)
assert(Game.frame(g):find("YOU WIN", 1, true))

g = Game.new({"#######", "#@E.*.#", "#######"})
equal(Game.move(g, "d"), false)
equal(Game.move(g, "invalid"), false)
equal(g.moves, 0)
assert(not pcall(Game.new, {"###", "#@#", "###"}))
assert(not pcall(Game.new, {"#####", "#@E#", "#####"}))
assert(not pcall(Game.new, {"#####", "#@?E#", "#####"}))

g = Game.new({"#######", "#@...E#", "#.B  .#", "#######"})
assert(Game.frame(g):find("#.B  .#", 1, true))
equal(Game.move(g, "w"), false)
equal(g.beetle.x, 3)
assert(Game.move(g, "d"))
assert(Game.move(g, "d"))
equal(g.beetle.x, 5)
assert(Game.move(g, "d"))
equal(g.beetle.x, 4)
assert(Game.move(g, "a"))
equal(g.beetle.x, 3)
assert(Game.move(g, "s"))
equal(g.beetle.x, 4)
equal(g.lost, true)
assert(Game.frame(g):find("GAME OVER", 1, true))
equal(Game.move(g, "a"), false)
equal(Game.move(g, "e"), false)

g = Game.new({"#######", "#@B  E#", "#.....#", "#######"})
assert(Game.move(g, "d"))
equal(g.lost, true)

g = Game.new({"#######", "#@B  E#", "#.....#", "#######"})
assert(Game.move(g, "e"))
assert(Game.frame(g):find("#@b  E#", 1, true))
equal(Game.move(g, "d"), false)
equal(Game.move(g, "e"), false)
equal(g.beetle.stun, 2)
assert(Game.move(g, "s"))
assert(Game.move(g, "d"))
equal(g.beetle.stun, 0)
equal(g.beetle.x, 3)
assert(Game.move(g, "d"))
equal(g.beetle.x, 4)
equal(Game.move(g, "e"), true)
assert(Game.move(g, "d"))
assert(Game.move(g, "d"))
equal(Game.move(g, "e"), false)

local seed = 42
local function random(n)
    seed = (seed * 48271) % 2147483647
    return seed % n + 1
end
local keys = {"w", "a", "s", "d", "e", "?"}
for run = 1, 100 do
    g = Game.new()
    local original = Game.new()
    for step = 1, 500 do
        if g.lost or g.won then g = Game.new() end
        Game.move(g, keys[random(#keys)])
        assert(g.x >= 1 and g.x <= g.width and g.y >= 1 and g.y <= g.height)
        assert(g.cells[g.y][g.x] ~= "#")
        local beetle = g.beetle
        equal(g.cells[beetle.y][beetle.x], " ")
        equal(g.lost, beetle.x == g.x and beetle.y == g.y)
        assert(beetle.stun >= 0 and beetle.stun <= 2)
        local remaining = 0
        for y = 1, g.height do
            for x = 1, g.width do
                if original.cells[y][x] == "#" then equal(g.cells[y][x], "#") end
                if g.cells[y][x] == "*" then remaining = remaining + 1 end
            end
        end
        equal(g.collected + remaining, g.total)
        if g.won then equal(g.collected, g.total) end
    end
end
local function play(keys)
    for key in keys:gmatch("[wasd]") do handle(key) end
end

local initial_frame = frame()
assert(initial_frame:find("Level 1/2", 1, true))
handle("D")
handle("r")
equal(frame(), initial_frame)

play("dddddd ss w ddddddd sss aaa ddd wwww")
assert(frame():find("Level 2/2", 1, true))
assert(frame():find("Crystals: 0/4   Moves: 0", 1, true))
play("dd ss aa ss ddddddddd wwww d")
assert(frame():find("Crystals: 4/4", 1, true))
assert(frame():find("YOU WIN", 1, true))
handle("r")
equal(frame(), initial_frame)
print("PASS: game rules, map validation, both levels, 50000 generated moves (seed 42)")
