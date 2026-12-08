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
equal(g.cells[2][3], " ") -- soil becomes a tunnel
equal(Game.move(g, "d"), true)
equal(g.collected, 1)
Game.move(g, "a"); Game.move(g, "d")
equal(g.collected, 1) -- revisiting a crystal cannot collect twice
Game.move(g, "d"); Game.move(g, "d")
equal(g.won, true)
equal(Game.move(g, "a"), false)
assert(Game.frame(g):find("YOU WIN", 1, true))

g = Game.new({"#######", "#@E.*.#", "#######"})
equal(Game.move(g, "d"), false) -- exit is locked before collection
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
equal(g.beetle.x, 3) -- the beetle doesn't enter the miner's cell
equal(Game.move(g, "a"), false)
equal(g.beetle.x, 3)

-- Reproducible property testing: no dependence on platform random generators.
local seed = 42
local function random(n)
    seed = (seed * 48271) % 2147483647
    return seed % n + 1
end
local keys = {"w", "a", "s", "d", "?"}
for run = 1, 100 do
    g = Game.new()
    local original = Game.new()
    for step = 1, 500 do
        Game.move(g, keys[random(#keys)])
        assert(g.x >= 1 and g.x <= g.width and g.y >= 1 and g.y <= g.height)
        assert(g.cells[g.y][g.x] ~= "#")
        local beetle = g.beetle
        equal(g.cells[beetle.y][beetle.x], " ")
        assert(beetle.x ~= g.x or beetle.y ~= g.y)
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
-- Host callback integration and reset.
handle("D"); handle("r")
equal(frame(), Game.frame(Game.new()))
print("PASS: game rules, map validation, callbacks, 50000 generated moves (seed 42)")
