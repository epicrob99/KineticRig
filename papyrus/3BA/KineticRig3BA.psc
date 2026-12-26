Scriptname KineticRig3BA Hidden

; Values are save-local. The native side owns the session and input queue.
Function Problem(Int session, Int reason) Global Native

; A second route for saves where direct quest method dispatch did not start.
Function Bootstrap(Int session) Global
    If !Current(session)
        Return
    EndIf
    Mus3BAddonMCM owner = Game.GetFormFromFile(0x815, "3BBB.esp") as Mus3BAddonMCM
    If owner
        owner.KRLoad(session)
    Else
        Problem(session, 1)
    EndIf
EndFunction

Bool Function Attach(Int session, Quest owner, FormList actors, Int[] values, Form[] records) Global Native
Bool Function Current(Int session) Global Native
Function Request(Actor target, Int action, Int groupBits = 0) Global Native
