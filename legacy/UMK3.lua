local base="Local\\UMK3_"..assert(os.getenv("UMK_SESSION"),"Use Jogar.cmd").."_"
local test=os.getenv("UMK_TEST")
local stream=test and assert(io.open(test,"w"))
local function log(s)
    if stream then stream:write(s,"\n") end
end
movie.setreadonly(false)
log("connected")
memory.write_u32_le(0,0xffffffff,"Video")
while true do
    if test then
        local n=emu.framecount()
        joypad.set({["P1 Start"]=n>=240 and n<245,["P2 HP"]=n>=330 and n<335})
    end
    emu.frameadvance()
    local target=memory.read_bytes_as_binary_string(0,4,"Pad")
    if target~="\0\0\0\0" then
        comm.mmfCopyFromMemory(base.."pad",0,8,"Pad")
        if test then
            local keys=string.unpack("<I4",memory.read_bytes_as_binary_string(4,4,"Pad"))
            if keys~=0 then log("buttons "..keys) end
        end
        local t=os.time()
        if stream and string.unpack("<I4",target)%240==0 then stream:flush() end
        local once=true
        local waiting=false
        repeat
            local ok,ack=pcall(comm.mmfRead,base.."video",4)
            if once and test and not ok then log(tostring(ack)); once=false end
            if ok and ack==target then break end
            if os.time()-t>120 then client.pause(); error("UMK3 x64 timeout") end
            if os.time()-t>=1 then
                if not client.ispaused() then client.pause(); waiting=true end
                emu.yield()
            else client.sleep(1) end
        until false
        if waiting then client.unpause() end
        comm.mmfCopyToMemory(base.."video",0,2073604,"Video")
        if test and (string.unpack("<I4",target)<30 or string.unpack("<I4",target)%120==0) then log(os.time().." "..string.unpack("<I4",target)) end
    end
end
