Scriptname MusActorPhysicsAlias extends ReferenceAlias

Mus3BPhysicsManager Property PM Auto

Event OnPlayerLoadGame()
    ; The DLL also restores on a new game. This event can arrive first.
    If PM
        PM.Version = 4
        PM.ApplyActorList()
    EndIf
EndEvent
