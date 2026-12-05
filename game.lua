-- Dig-Bug: platform-independent rules. ASCII keeps terminal output portable.
local Game = {}
local level = {
    "################",
    "#@..*.....#...E#",
    "#..###.........#",
    "#......*...##..#",
    "#..##..........#",
    "#.......#..*...#",
    "################",
}
local directions = { w = {0, -1}, a = {-1, 0}, s = {0, 1}, d = {1, 0} }

function Game.new(rows)
    rows = rows or level
    assert(type(rows) == "table" and #rows >= 3, "map must have at least three rows")
    assert(type(rows[1]) == "string" and #rows[1] >= 3, "map is too narrow")
    local g = { cells = {}, width = #rows[1], height = #rows,
        collected = 0, total = 0, moves = 0, won = false }
    local players, exits = 0, 0
    for y, row in ipairs(rows) do
        assert(type(row) == "string" and #row == g.width, "map must be rectangular")
        g.cells[y] = {}
        for x = 1, #row do
            local tile = row:sub(x, x)
            assert(tile:match("^[#%. *@E]$"), "unknown map tile")
            if y == 1 or y == g.height or x == 1 or x == g.width then
                assert(tile == "#", "map must have a stone border")
            end
            if tile == "@" then
                players = players + 1
                g.x, g.y = x, y
                tile = " "
            elseif tile == "*" then
                g.total = g.total + 1
            elseif tile == "E" then
                exits = exits + 1
            end
            g.cells[y][x] = tile
        end
    end
    assert(players == 1 and exits == 1, "map needs exactly one player and one exit")
    return g
end

function Game.move(g, key)
    if g.won then return false end
    local delta = directions[key]
    if not delta then return false end
    local x, y = g.x + delta[1], g.y + delta[2]
    if x < 1 or x > g.width or y < 1 or y > g.height then return false end
    local tile = g.cells[y][x]
    if tile == "#" or (tile == "E" and g.collected < g.total) then return false end
    g.x, g.y, g.moves = x, y, g.moves + 1
    if tile == "*" then g.collected = g.collected + 1 end
    if tile == "." or tile == "*" then g.cells[y][x] = " " end
    if tile == "E" then g.won = true end
    return true
end

function Game.frame(g)
    local lines = {"DIG-BUG / PODZEMKA", string.format("Crystals: %d/%d   Moves: %d", g.collected, g.total, g.moves)}
    for y = 1, g.height do
        local row = {}
        for x = 1, g.width do
            row[x] = x == g.x and y == g.y and "@" or g.cells[y][x]
        end
        lines[#lines + 1] = table.concat(row)
    end
    lines[#lines + 1] = g.won and "YOU WIN! R + Enter to restart." or "@ miner  . soil  # stone  * crystal  E exit (collect all first)"
    return table.concat(lines, "\n")
end

local current = Game.new()
function frame() return Game.frame(current) end
function handle(key)
    key = key:lower()
    if key == "r" then current = Game.new() else Game.move(current, key) end
end
return Game
