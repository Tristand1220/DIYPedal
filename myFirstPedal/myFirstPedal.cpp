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
#define POT1 A1 // was A1
#define POT2 A1 1// was A11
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
			out[0][i] = (wet * 0.75) + (in[0][i] * 0.25);
		}

	}
}

int main(void)
{
	hw.Init();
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

	while(1) {}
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

	// Getting distortion amount from knob four
	// distortionAmount = hw.adc.GetFloat(KnobFour) * 50.0f + 1.0f;

	//For Chorus...
	rate = fmap(hw.adc.GetFloat(KnobOne), 0.1f, 5.0f, Mapping::EXP);
	depth = fmap(hw.adc.GetFloat(KnobTwo), 0.0f, 1.0f, Mapping::EXP);
	cutoff = fmap(hw.adc.GetFloat(KnobThree), 500.0f, 15000.0f, Mapping::LOG); //Uncommnet when you get third knob

	chorus.SetLfoFreq(rate);
	chorus.SetLfoDepth(depth);
	lpf.SetFrequency(cutoff);

}