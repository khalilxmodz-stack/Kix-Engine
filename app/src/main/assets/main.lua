-- Main gameplay script: called once per RUN frame.
local move_speed = 4.0

function update(dt)
    local stick = Joystick.left
    if stick.active then
        Kix.move_selected(stick.x * move_speed * dt, 0, -stick.y * move_speed * dt)
    end

    if Input.is_down("KEY_W") then
        local x, y, z = Kix.get_selected_position()
        if x then
            Kix.set_selected_position(x, y, z - move_speed * dt)
        end
    end
end
