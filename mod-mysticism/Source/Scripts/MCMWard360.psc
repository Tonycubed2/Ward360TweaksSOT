Scriptname MCMWard360 extends SKI_ConfigBase

int howhigh
int howhigha

Event OnConfigInit()
ModName = "360 Ward Tweaks"
Pages = new string[1]
Pages[0] = "Settings"








EndEvent

Event OnPageReset(string a_page)

If (a_page == "Settings")
		SetCursorPosition(0)
		AddHeaderOption("MOD Settings")
		AddTextOption("Current Version: 1.0", "" )
		;AddEmptyOption()
		SetCursorPosition(1)
		AddEmptyOption()
		howhigh = AddSliderOption("350 shield at level: ", RestorationLevel.GetValueInt())
endif


EndEvent


Event OnOptionSliderOpen(Int a_option)    ; SLIDERS
	
	If (a_option == howhigh)
		SetSliderDialogStartValue(RestorationLevel.GetValueInt())
		SetSliderDialogDefaultValue(50)
		SetSliderDialogRange(1, 100)
		SetSliderDialogInterval(1)
	EndIf


EndEvent


Event OnOptionSliderAccept(Int a_option, Float a_value)
	
	If (a_option == howhigh  )
		howhigha = a_value As Int
		SetSliderOptionValue(a_option, a_value)
		Restorationlevel.SetValueInt(howhigha)
	EndIf

EndEvent





GlobalVariable Property RestorationLevel  Auto  
