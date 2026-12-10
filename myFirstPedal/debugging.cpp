#include "daisy_seed.h"
#include "daisysp.h"

using namespace daisy;
using namespace daisy::seed;
using namespace daisysp;

DaisySeed hw;

// Add KnobFour for distortion control
enum AdcChannel{
	KnobOne,
	KnobTwo,
	KnobThree,
	NUM_ADC_CHANNELS
};

void InitalizeADC();
void ProcessADC();

//Hardware specifications
#define POT1 A11 // was A1
#define POT2 A1 // was A11
#define POT3 A10 // was A10
// #define POT4 TBD .... // Controls distortion amount
#define LED D8 // was D8
#define SWITCH D13 // footswitch was D13

//Controls distortion amount applied to signal
float distortionAmount = 5.0f;
bool hardClip = true;

//Chrous Effect - default values
OnePole lpf; // low pass filter
Chorus chorus;
float feedback = 0.3f;
float chrous_delayms = 15.0f;
float rate = 0.8f;
float depth = 0.3f;
float cutoff = 10000.0f; 
GPIO led;

bool bypass = true; //Starts effects as off
Switch footswitch; // Connect to D and GND

// --- DEBUG ---
// Snapshot of switch/LED state, written inside the audio callback (ProcessADC)
// and read back out in the main loop for printing. volatile because it's
// written on the audio ISR thread and read on the main thread.
volatile bool   dbg_raw      = false; // unfiltered electrical pin read
volatile bool   dbg_pressed  = false; // debounced held-state
volatile bool   dbg_rising   = false; // debounced rising-edge event
volatile bool   dbg_bypass   = true;
// -------------


void AudioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size)
{
	// float distorted_signal; // For distorted signal
	float wet; //For Chorus signal

	ProcessADC();

	
	for (size_t i = 0; i < size; i++)
	{	
		//Chrous Effect - processing signal through low pass filter, then adding chorus effect through daisy function
		wet = in[0][i];
		wet = lpf.Process(wet);
		wet = chorus.Process(wet);
		out[0][i] = wet;

		if(bypass){
			out[0][i] = in[0][i];

		}else{
			out[0][i] = wet;
		}

	}
}

int main(void)
{
	hw.Init();

	// --- DEBUG ---
	// Starts the USB CDC virtual serial port. Passing "true" makes the
	// board HALT here until a serial terminal actually opens the port,
	// so you don't miss the early output. Open a serial monitor (e.g.
	// screen /dev/tty.usbmodem* , PuTTY, CoolTerm, or the Arduino IDE's
	// Serial Monitor) at any baud rate -- USB CDC ignores the baud
	// setting -- then reset the Seed if it doesn't print anything.
	hw.StartLog(true);
	hw.PrintLine("Daisy Seed debug logger started");
	// -------------

	hw.SetAudioBlockSize(4); // number of samples handled per callback
	hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);
	
	//For Chorus...
	float sample_rate = hw.AudioSampleRate();

	InitalizeADC();

	// Chrous initilaization - setting parameters and starting audio
	chorus.Init(sample_rate);
	chorus.SetFeedback(feedback);
	chorus.SetDelayMs(chrous_delayms);
	chorus.SetLfoDepth(depth);
	chorus.SetLfoFreq(rate);

	// Low pass filter
	lpf.Init();
	lpf.SetFilterMode(OnePole::FILTER_MODE_LOW_PASS);
	lpf.SetFrequency(cutoff);

	hw.StartAudio(AudioCallback);
	// End of Chorus Iniitalization

	// --- DEBUG ---
	// Printing from inside the audio callback itself would be too slow
	// and would glitch the audio, so we print here in the main loop
	// instead, throttled to 5x/second, from the volatile snapshot
	// variables that ProcessADC() updates on every audio block.
	uint32_t last_print = System::GetNow();
	while(1)
	{
		if(System::GetNow() - last_print > 200)
		{
			last_print = System::GetNow();
			hw.PrintLine(
				"SW raw=%d  pressed=%d  rising=%d  |  bypass=%d  LED_pin=%d",
				dbg_raw,
				dbg_pressed,
				dbg_rising,
				dbg_bypass,
				!dbg_bypass);
			dbg_rising = false; // clear the latch after reporting it
		}
	}
	// -------------
}

//Initializing analog to digital
void InitalizeADC(){

	// Declaring array of channels for potentiometers
	AdcChannelConfig adcChannelConfig[NUM_ADC_CHANNELS];
	adcChannelConfig[KnobOne].InitSingle(POT1);
	adcChannelConfig[KnobTwo].InitSingle(POT2);
	adcChannelConfig[KnobThree].InitSingle(POT3);

	//Initiliazing LED
	led.Init(LED, GPIO::Mode::OUTPUT, GPIO::Pull::NOPULL);

	// Initiliazing footswitch
	footswitch.Init(SWITCH);
	

	// LED matches bypass state
	hw.SetLed(!bypass);


	//Telling what is being used to the hardware
	hw.adc.Init(adcChannelConfig, NUM_ADC_CHANNELS);
	hw.adc.Start();
}

//Processing and putting into variables
void ProcessADC(){

	footswitch.Debounce(); //Check to see if it is on
	bypass ^= footswitch.RisingEdge(); // Changes state of footswitch based on bit-wise operation
	hw.SetLed(!bypass); // LED is turned on or off based on bypass

	// --- DEBUG ---
	// Latch this block's values into the volatile snapshot so the main
	// loop can print them without touching the Switch object directly
	// from a second thread of execution.
	dbg_raw     = footswitch.RawState();
	dbg_pressed = footswitch.Pressed();
	dbg_rising  = dbg_rising || footswitch.RisingEdge(); // OR-latch so a
	                                                      // brief edge isn't
	                                                      // missed between prints
	dbg_bypass  = bypass;
	// -------------

	// Getting distortion amount from knob four
	// distortionAmount = hw.adc.GetFloat(KnobFour) * 50.0f + 1.0f;

	//For Chorus...
	rate = fmap(hw.adc.GetFloat(KnobOne), 0.1f, 5.0f, Mapping::EXP);
	depth = fmap(hw.adc.GetFloat(KnobTwo), 0.0f, 1.0f, Mapping::EXP);
	cutoff = fmap(hw.adc.GetFloat(KnobThree), 500.0f, 15000.0f, Mapping::EXP); //Uncommnet when you get third knob

	chorus.SetLfoFreq(rate);
	chorus.SetLfoDepth(depth);
	lpf.SetFrequency(cutoff);

}