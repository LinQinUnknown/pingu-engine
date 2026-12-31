function Update(dt)
    local x, y, z = engine.get(self.kind, self.index, "rotation")
    engine.set(self.kind, self.index, "rotation", x, (y + 60 * dt) % 360, z)
end
