Scriptname KineticRig3BA Hidden

; Values are save-local. The native side owns the session and input queue.
Bool Function Attach(Int session, Quest owner, FormList actors, Int[] values, Form[] records) Global Native
Bool Function Current(Int session) Global Native
Function Request(Actor target, Int action, Int groupBits = 0) Global Native
