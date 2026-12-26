Scriptname Mus3BAddonMCM extends Quest
; This class name is referenced by the original 3BBB quest and spells.
; Keep the original auto-property storage, without a SkyUI parent.
Actor Property PlayerRef Auto
Mus3BPhysicsManager Property PM Auto
Armor Property SMPONObjectP48 Auto
Armor Property SMPONObjectP50 Auto
Armor Property SMPONObjectP51 Auto
Armor Property SMPONObjectP60 Auto
Armor Property SMPONObjectFA48 Auto
Armor Property SMPONObjectFA50 Auto
Armor Property SMPONObjectFA51 Auto
Armor Property SMPONObjectFA60 Auto
Armor Property SMPONObjectFB48 Auto
Armor Property SMPONObjectFB50 Auto
Armor Property SMPONObjectFB51 Auto
Armor Property SMPONObjectFB60 Auto
Armor Property SMPONObjectFC48 Auto
Armor Property SMPONObjectFC50 Auto
Armor Property SMPONObjectFC51 Auto
Armor Property SMPONObjectFC60 Auto
Armor Property SMPONObjectFD48 Auto
Armor Property SMPONObjectFD50 Auto
Armor Property SMPONObjectFD51 Auto
Armor Property SMPONObjectFD60 Auto
Spell Property Pspell Auto
Spell Property FAspell Auto
Spell Property FMultispell Auto
Int Property PKEY_Default = 78 AutoReadOnly Hidden
Int Property NPCKEY_Default = 73 AutoReadOnly Hidden
Int Property PKEY = 78 Auto Hidden
Int Property NPCDKEY = 73 Auto Hidden
Int Property CupNum = 3 Auto Hidden
Int Property FnumIndex = 0 Auto Hidden
Int Property PsTIndex = 1 Auto Hidden
Int Property NPCsTIndex = 1 Auto Hidden
Bool Property PlayerGenderToggle = True Auto Hidden
Bool Property NPCGenderToggle = True Auto Hidden
Bool Property PlayerSpellToggle Auto Hidden
Bool Property NPCSpellToggle Auto Hidden
Bool Property PhysicsReset = True Auto Hidden
Bool Property ClearToggle Auto Hidden
Bool Property NPCMultiToggle Auto Hidden
Bool Property NPCMultiAddToggle = True Auto Hidden
String[] Property CupList Auto Hidden
String[] Property SlotList Auto Hidden
String Property S48 = "$SLOT48" AutoReadOnly Hidden
String Property S50 = "$SLOT50" AutoReadOnly Hidden
String Property S51 = "$SLOT51" AutoReadOnly Hidden
String Property S60 = "$SLOT60" AutoReadOnly Hidden
String Property Acup = "$ACup" AutoReadOnly Hidden
String Property Bcup = "$BCup" AutoReadOnly Hidden
String Property Ccup = "$CCup" AutoReadOnly Hidden
String Property Dcup = "$DCup" AutoReadOnly Hidden
String Property SLOTINFO = "$SLOTINFO" AutoReadOnly Hidden
Bool Property KRCustomGroups Auto Hidden
Int Property KRResetMode Auto Hidden
Int KRSession
Int KRRevision

Function KRLoad(Int session)
    If !KineticRig3BA.Current(session)
        Return
    EndIf
    ; Only recover empty links. The DLL still checks all identities before accepting the snapshot.
    If !PM
        PM = Game.GetFormFromFile(0x84A, "3BBB.esp") as Mus3BPhysicsManager
    EndIf
    If !PM
        KineticRig3BA.Problem(session, 2)
        Return
    EndIf
    If !PM.ActorPhysicsList
        PM.ActorPhysicsList = Game.GetFormFromFile(0x849, "3BBB.esp") as FormList
    EndIf
    If !PM.ActorPhysicsList
        KineticRig3BA.Problem(session, 3)
        Return
    EndIf
    GoToState("")
    PlayerRef = Game.GetPlayer()
    UpdateKeyRegistration()
    If !SlotList
        SlotList = new String[4]
        SlotList[0] = S48
        SlotList[1] = S50
        SlotList[2] = S51
        SlotList[3] = S60
    EndIf
    If !CupList
        CupList = new String[4]
        CupList[0] = Acup
        CupList[1] = Bcup
        CupList[2] = Ccup
        CupList[3] = Dcup
    EndIf
    Int[] v = new Int[22]
    v[0] = PKEY as Int
    v[1] = NPCDKEY as Int
    v[2] = CupNum as Int
    v[3] = PsTIndex as Int
    v[4] = NPCsTIndex as Int
    v[5] = PlayerGenderToggle as Int
    v[6] = NPCGenderToggle as Int
    v[7] = PlayerSpellToggle as Int
    v[8] = NPCSpellToggle as Int
    v[9] = PhysicsReset as Int
    v[10] = PM.CheckLogging as Int
    v[11] = PM.SwitchLogging as Int
    v[12] = NPCMultiToggle as Int
    v[13] = NPCMultiAddToggle as Int
    v[14] = PM.BreastSMP as Int
    v[15] = PM.BellySMP as Int
    v[16] = PM.ButtSMP as Int
    v[17] = PM.ThighSMP as Int
    v[18] = PM.VaginaSMP as Int
    v[19] = PM.VaginaCollisionSMP as Int
    v[20] = KRCustomGroups as Int
    v[21] = KRResetMode as Int
    Form[] records = new Form[24]
    records[0] = SMPONObjectP48
    records[1] = SMPONObjectP50
    records[2] = SMPONObjectP51
    records[3] = SMPONObjectP60
    records[4] = SMPONObjectFA48
    records[5] = SMPONObjectFA50
    records[6] = SMPONObjectFA51
    records[7] = SMPONObjectFA60
    records[8] = SMPONObjectFB48
    records[9] = SMPONObjectFB50
    records[10] = SMPONObjectFB51
    records[11] = SMPONObjectFB60
    records[12] = SMPONObjectFC48
    records[13] = SMPONObjectFC50
    records[14] = SMPONObjectFC51
    records[15] = SMPONObjectFC60
    records[16] = SMPONObjectFD48
    records[17] = SMPONObjectFD50
    records[18] = SMPONObjectFD51
    records[19] = SMPONObjectFD60
    records[20] = Pspell
    records[21] = FAspell
    records[22] = FMultispell
    records[23] = PM
    If KRSession != session
        KRSession = session
        KRRevision = 0
    EndIf
    KineticRig3BA.Attach(session, Self, PM.ActorPhysicsList, v, records)
EndFunction

Function KRSave(Int session, Int revision, Int[] v)
    If session != KRSession || revision <= KRRevision || !KineticRig3BA.Current(session) || v.Length != 22
        Return
    EndIf
    KRRevision = revision
    PKEY = v[0]
    NPCDKEY = v[1]
    CupNum = v[2]
    PsTIndex = v[3]
    NPCsTIndex = v[4]
    PlayerGenderToggle = v[5] as Bool
    NPCGenderToggle = v[6] as Bool
    PlayerSpellToggle = v[7] as Bool
    NPCSpellToggle = v[8] as Bool
    PhysicsReset = v[9] as Bool
    PM.CheckLogging = v[10] as Bool
    PM.SwitchLogging = v[11] as Bool
    NPCMultiToggle = v[12] as Bool
    NPCMultiAddToggle = v[13] as Bool
    PM.BreastSMP = v[14] as Bool
    PM.BellySMP = v[15] as Bool
    PM.ButtSMP = v[16] as Bool
    PM.ThighSMP = v[17] as Bool
    PM.VaginaSMP = v[18] as Bool
    PM.VaginaCollisionSMP = v[19] as Bool
    KRCustomGroups = v[20] as Bool
    KRResetMode = v[21]
    PM.PhysicsResetOn = PhysicsReset
EndFunction

Function KRList(Int session, Actor who, Bool enabled)
    If session != KRSession || !who || !KineticRig3BA.Current(session)
        Return
    EndIf
    If enabled
        If !PM.ActorPhysicsList.HasForm(who)
            PM.ActorPhysicsList.AddForm(who)
        EndIf
    Else
        PM.ActorPhysicsList.RemoveAddedForm(who)
    EndIf
EndFunction

Function KRCast(Int session)
    If session == KRSession && KineticRig3BA.Current(session) && FMultispell
        FMultispell.Cast(PlayerRef)
    EndIf
EndFunction

Function UpdateKeyRegistration()
    ; Retire registrations inherited from the old menu on existing saves.
    UnregisterForAllKeys()
    UnregisterForCrosshairRef()
EndFunction
Event OnGameReload()
    UpdateKeyRegistration()
EndEvent
Int Function GetVersion()
    Return 14
EndFunction
Function P_Toggle(Bool toggle)
    KineticRig3BA.Request(None, 18, toggle as Int)
EndFunction
Function NPC_Toggle(Bool toggle)
    KineticRig3BA.Request(None, 19, toggle as Int)
EndFunction
Function PlayerSMP()
    KineticRig3BA.Request(Game.GetPlayer(), 0)
EndFunction
Function NPCSMP(Actor akTarget)
    If akTarget != Game.GetPlayer()
        KineticRig3BA.Request(akTarget, 0)
    EndIf
EndFunction
Function MultilpleSMP(Actor akTarget)
    If akTarget != Game.GetPlayer()
        KineticRig3BA.Request(akTarget, 3)
    EndIf
EndFunction
Function AddNPCSMP(Actor akTarget)
    If akTarget != Game.GetPlayer()
        KineticRig3BA.Request(akTarget, 1)
    EndIf
EndFunction
Function RemoveSMP(Actor akTarget, Bool isSpell = False)
    If !isSpell || akTarget != Game.GetPlayer()
        KineticRig3BA.Request(akTarget, 2)
    EndIf
EndFunction
Function CLEAR_ActorList()
    KineticRig3BA.Request(None, 16)
EndFunction
State BlockedEvents
EndState
