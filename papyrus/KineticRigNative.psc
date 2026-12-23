Scriptname KineticRigNative Hidden

; Changes are queued for the next game-thread collection.
; A disabled actor keeps its per-node choices until enabled again.
Bool Function SetActorPhysics(Actor target, Bool running) Global Native
Bool Function SetNodePhysics(Actor target, String[] nodes, Bool running) Global Native
; Optional integration. A complete list replaces nearest-NPC estimates until reset or game load.
Bool Function SetSBPNPCs(Actor[] targets, Bool useList = True) Global Native
Function RebindActor(Actor target) Global Native
Function ReloadRigs() Global Native
String Function ReleaseVersion() Global Native

; Apply both normalized weights as one transaction.
Bool Function SetRigMix(Actor target, String motionKey, Float motionWeight, String contactKey, Float contactWeight) Global Native
; One XYZR point describes a sphere. Two describe a tapered capsule.
Bool Function PutVolume(Actor target, String bone, Int slot, Float[] points, Float scaleWeight = 1.0, Bool receiver = False) Global Native
Bool Function RemoveVolume(Actor target, String bone, Int slot, Bool receiver = False) Global Native

Bool Function SetBonePhysics(Actor target, String bone, Bool running) Global
    If !target || bone == ""
        Return False
    EndIf
    String[] selection = new String[1]
    selection[0] = bone
    Return SetNodePhysics(target, selection, running)
EndFunction
