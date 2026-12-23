Scriptname MusSOSManagerGlobal Hidden

Function SOSPhysicsAccess(Actor target, Bool isEnable) Global
    CBPCSOS(target, isEnable)
EndFunction

Function CBPCSOS(Actor target, Bool isEnable) Global
    If isEnable
        KineticRig3BA.Request(target, 6, 64)
    Else
        KineticRig3BA.Request(target, 7, 64)
    EndIf
EndFunction

Function CBPCSOSReset(Actor target) Global
    KineticRig3BA.Request(target, 8, 64)
EndFunction
