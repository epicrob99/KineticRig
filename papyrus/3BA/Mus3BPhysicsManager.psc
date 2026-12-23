Scriptname Mus3BPhysicsManager extends Quest
; Retain the public manager interface and its save-backed flags.
FormList Property ActorPhysicsList Auto
Int Property Version = 4 Auto Hidden
Bool Property CheckLogging = True Auto Hidden
Bool Property SwitchLogging = True Auto Hidden
Bool Property PhysicsResetOn = True Auto Hidden
Bool Property BreastSMP = True Auto Hidden
Bool Property BellySMP = True Auto Hidden
Bool Property ButtSMP = True Auto Hidden
Bool Property ThighSMP = True Auto Hidden
Bool Property VaginaSMP = True Auto Hidden
Bool Property VaginaCollisionSMP = True Auto Hidden
String Property LPreBreast01Name = "L PreBreast01" AutoReadOnly
String Property LBreast01Name = "L Breast01" AutoReadOnly
String Property LPreBreast02Name = "L PreBreast02" AutoReadOnly
String Property LBreast02Name = "L Breast02" AutoReadOnly
String Property LPreBreast03Name = "L PreBreast03" AutoReadOnly
String Property LBreast03Name = "L Breast03" AutoReadOnly
String Property RPreBreast01Name = "R PreBreast01" AutoReadOnly
String Property RBreast01Name = "R Breast01" AutoReadOnly
String Property RPreBreast02Name = "R PreBreast02" AutoReadOnly
String Property RBreast02Name = "R Breast02" AutoReadOnly
String Property RPreBreast03Name = "R PreBreast03" AutoReadOnly
String Property RBreast03Name = "R Breast03" AutoReadOnly
String Property ButtLName = "NPC L Butt" AutoReadOnly
String Property LFrontThighName = "NPC L FrontThigh" AutoReadOnly
String Property LRearThighName = "NPC L RearThigh" AutoReadOnly
String Property LRearCalfName = "NPC L RearCalf [LrClf]" AutoReadOnly
String Property LPussy1Name = "NPC L Pussy01" AutoReadOnly
String Property LPussy2Name = "NPC L Pussy02" AutoReadOnly
String Property ButtRName = "NPC R Butt" AutoReadOnly
String Property RFrontThighName = "NPC R FrontThigh" AutoReadOnly
String Property RRearThighName = "NPC R RearThigh" AutoReadOnly
String Property RRearCalfName = "NPC R RearCalf [RrClf]" AutoReadOnly
String Property RPussy1Name = "NPC R Pussy01" AutoReadOnly
String Property RPussy2Name = "NPC R Pussy02" AutoReadOnly
String Property PelvisName = "NPC Pelvis [Pelv]" AutoReadOnly
String Property VaginaB1Name = "VaginaB1" AutoReadOnly
String Property Clitoral1Name = "Clitoral1" AutoReadOnly
String Property NPCBellyName = "NPC Belly" AutoReadOnly
String Property HDTBellyName = "HDT Belly" AutoReadOnly
String Property FileName = "CBBE 3BA/PhysicsManager" AutoReadOnly

Event OnInit()
    Version = 4
EndEvent

; Old callers can still request initialization. No arrays of fixed
; skeleton coordinates are needed with native captured transforms.
Function InitialArrays()
EndFunction
Function InitialPos()
EndFunction

Function ActorListAccess(Actor target, Bool IsRemovethis = False)
    If IsRemovethis
        KineticRig3BA.Request(target, 11)
    Else
        KineticRig3BA.Request(target, 12)
    EndIf
EndFunction

Function ApplyActorList()
    KineticRig3BA.Request(None, 5)
EndFunction
Function CancleActorList()
    KineticRig3BA.Request(None, 4)
EndFunction
Function CleanActorList()
    KineticRig3BA.Request(None, 16)
EndFunction
Function CBPCPhysicsAccess(Actor target, Bool Pstop = False, Bool initial = False)
    If Pstop
        KineticRig3BA.Request(target, 9, initial as Int)
    Else
        KineticRig3BA.Request(target, 10, initial as Int)
    EndIf
EndFunction

Function CBPCBreasts(Actor target, Bool Pstop = False)
    If Pstop
        KineticRig3BA.Request(target, 7, 1)
    Else
        KineticRig3BA.Request(target, 6, 1)
    EndIf
EndFunction
Function CBPCBreastsReset(Actor target)
    KineticRig3BA.Request(target, 8, 1)
EndFunction

Function CBPCBelly(Actor target, Bool Pstop = False)
    If Pstop
        KineticRig3BA.Request(target, 7, 2)
    Else
        KineticRig3BA.Request(target, 6, 2)
    EndIf
EndFunction
Function CBPCBellyReset(Actor target)
    KineticRig3BA.Request(target, 8, 2)
EndFunction

Function CBPCButts(Actor target, Bool Pstop = False)
    If Pstop
        KineticRig3BA.Request(target, 7, 4)
    Else
        KineticRig3BA.Request(target, 6, 4)
    EndIf
EndFunction
Function CBPCButtsReset(Actor target)
    KineticRig3BA.Request(target, 8, 4)
EndFunction

Function CBPCThigh(Actor target, Bool Pstop = False)
    If Pstop
        KineticRig3BA.Request(target, 7, 8)
    Else
        KineticRig3BA.Request(target, 6, 8)
    EndIf
EndFunction
Function CBPCThighReset(Actor target)
    KineticRig3BA.Request(target, 8, 8)
EndFunction

Function CBPCVagina(Actor target, Bool Pstop = False)
    If Pstop
        KineticRig3BA.Request(target, 7, 16)
    Else
        KineticRig3BA.Request(target, 6, 16)
    EndIf
EndFunction
Function CBPCVaginaReset(Actor target)
    KineticRig3BA.Request(target, 8, 16)
EndFunction

Function CBPCVaginaCollision(Actor target, Bool Pstop = False)
    If Pstop
        KineticRig3BA.Request(target, 7, 32)
    Else
        KineticRig3BA.Request(target, 6, 32)
    EndIf
EndFunction
Function CBPCVaginaCollisionReset(Actor target)
    KineticRig3BA.Request(target, 8, 32)
EndFunction

Function ChangePhysicsResetState(Bool isOn)
    PhysicsResetOn = isOn
    KineticRig3BA.Request(None, 17, isOn as Int)
EndFunction
Function DataManager(Int type)
    If type == 0
        DataManagerSave()
    ElseIf type == 1
        DataManagerLoad()
    EndIf
EndFunction
Function DataManagerSave()
    Int flags = (BreastSMP as Int) + 2 * (BellySMP as Int) + 4 * (ButtSMP as Int)
    flags += 8 * (ThighSMP as Int) + 16 * (VaginaSMP as Int) + 32 * (VaginaCollisionSMP as Int)
    KineticRig3BA.Request(None, 13, flags)
EndFunction
Function DataManagerLoad()
    KineticRig3BA.Request(None, 14)
EndFunction
