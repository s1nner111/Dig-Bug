local Game = {}
local levels = {
    {
        "################",
        "#@..*.....#...E#",
        "#..###.........#",
        "#......*...##..#",
        "#..##...B   ...#",
        "#.......#..*...#",
        "################",
    },
    {
        "#############",
        "#@....#...*E#",
        "###.#.#.##.##",
        "#*..#.B  ...#",
        "#.#.###.##..#",
        "#...*....*..#",
        "#############",
    },
}
local directions = { w = {0, -1}, a = {-1, 0}, s = {0, 1}, d = {1, 0} }

function Game.new(rows)
    rows = rows or levels[1]
    assert(type(rows) == "table" and #rows >= 3, "map must have at least three rows")
    assert(type(rows[1]) == "string" and #rows[1] >= 3, "map is too narrow")
    local g = { cells = {}, width = #rows[1], height = #rows,
        collected = 0, total = 0, moves = 0, won = false, lost = false }
    local players, exits = 0, 0
    for y, row in ipairs(rows) do
        assert(type(row) == "string" and #row == g.width, "map must be rectangular")
        g.cells[y] = {}
        for x = 1, #row do
            local tile = row:sub(x, x)
            assert(tile:match("^[#%. *@EB]$"), "unknown map tile")
            if y == 1 or y == g.height or x == 1 or x == g.width then
                assert(tile == "#", "map must have a stone border")
            end
            if tile == "@" then
                players = players + 1
                g.x, g.y = x, y
                tile = " "
            elseif tile == "B" then
                assert(not g.beetle, "map supports at most one beetle")
                g.beetle = { x = x, y = y, direction = 1, stun = 0 }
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

local function patrol(g)
    local beetle = g.beetle
    if not beetle then return end
    if beetle.stun > 0 then
        beetle.stun = beetle.stun - 1
        return
    end
    local row = g.cells[beetle.y]
    local next_x = beetle.x + beetle.direction
    if row[next_x] ~= " " then
        beetle.direction = -beetle.direction
        next_x = beetle.x + beetle.direction
    end
    if row[next_x] == " " then
        beetle.x = next_x
        g.lost = beetle.x == g.x and beetle.y == g.y
    end
end

function Game.move(g, key)
    if g.won or g.lost then return false end
    local beetle = g.beetle
    if key == "e" then
        if not beetle or beetle.stun > 0
            or math.abs(beetle.x - g.x) + math.abs(beetle.y - g.y) ~= 1 then
            return false
        end
        beetle.stun = 2
        g.moves = g.moves + 1
        return true
    end
    local delta = directions[key]
    if not delta then return false end
    local x, y = g.x + delta[1], g.y + delta[2]
    if x < 1 or x > g.width or y < 1 or y > g.height then return false end
    local tile = g.cells[y][x]
    if tile == "#" or (tile == "E" and g.collected < g.total) then return false end
    local touches_beetle = beetle and x == beetle.x and y == beetle.y
    if touches_beetle and beetle.stun > 0 then return false end
    g.x, g.y, g.moves = x, y, g.moves + 1
    if touches_beetle then
        g.lost = true
        return true
    end
    if tile == "*" then g.collected = g.collected + 1 end
    if tile == "." or tile == "*" then g.cells[y][x] = " " end
    if tile == "E" then g.won = true end
    if not g.won then patrol(g) end
    return true
end

function Game.frame(g)
    local title = "DIG-BUG / PODZEMKA"
    if g.level then title = string.format("%s   Level %d/%d", title, g.level, #levels) end
    local lines = {title, string.format("Crystals: %d/%d   Moves: %d", g.collected, g.total, g.moves)}
    for y = 1, g.height do
        local row = {}
        for x = 1, g.width do
            row[x] = g.cells[y][x]
        end
        if y == g.y then row[g.x] = "@" end
        if g.beetle and y == g.beetle.y then
            row[g.beetle.x] = g.beetle.stun > 0 and "b" or "B"
        end
        lines[#lines + 1] = table.concat(row)
    end
    if g.won then
        lines[#lines + 1] = "YOU WIN! R + Enter to restart."
    elseif g.lost then
        lines[#lines + 1] = "GAME OVER! R + Enter to restart."
    else
        lines[#lines + 1] = "@ miner  . soil  # stone  * crystal  B beetle  b stunned  E exit"
    end
    return table.concat(lines, "\n")
end

local function start_level(number)
    local game = Game.new(levels[number])
    game.level = number
    return game
end

local current = start_level(1)
function frame() return Game.frame(current) end
function handle(key)
    key = key:lower()
    if key == "r" then
        current = start_level(1)
    elseif Game.move(current, key) and current.won and current.level < #levels then
        current = start_level(current.level + 1)
    end
end
return Game
