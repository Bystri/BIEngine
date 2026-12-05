import BIEActor
import BIGActor

from CharacterCommands.CharacterCommand import CharacterCommand

class MovementCommand(CharacterCommand):
    def __init__(self, actor : BIEActor.Actor, inputVector):
        CharacterCommand.__init__(self, actor)
        
        self.locomotionInfoComponent = actor.GetComponent("LocomotionInfoComponent")
        self.inputVector = inputVector
        
    def OnUpdate(self, dt):
        self.locomotionInfoComponent.SetInputVel(self.inputVector)
        self.Succeed()