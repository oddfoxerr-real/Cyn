#include "../audiopassthru/src/AudioPassthru/CynNatureDsp.h"
#include <iostream>
#include <algorithm>
#include <limits>
static double tone(unsigned freq,std::uint64_t state){
    CynNatureDsp dsp; std::vector<float> buf(48000*3);
    for(unsigned i=0;i<buf.size();++i)buf[i]=.25f*std::sin(6.283185307*freq*i/48000.);
    dsp.process(buf.data(),static_cast<int>(buf.size()),1,48000,state);
    double power=0;for(unsigned i=96000;i<buf.size();++i){if(!std::isfinite(buf[i]))return -1;power+=buf[i]*buf[i];}
    return std::sqrt(power/48000);
}
int main(){
    double bass=tone(100,128),treble=tone(6000,128);
    if(!(bass>.10&&treble>0&&treble<bass*.45))return 1;
    CynNatureDsp dsp;std::vector<float> a(48000*2,0);
    std::uint64_t room=(255ull<<8)|(200ull<<16)|(255ull<<24);
    dsp.process(a.data(),48000,2,48000,room);
    a[0]=.5f;dsp.process(a.data(),48000,2,48000,room);
    float tail=0;for(unsigned i=2000;i<a.size();++i)tail=(std::max)(tail,std::abs(a[i]));
    if(!(tail>.001f))return 2;
    std::fill(a.begin(),a.end(),.23f);for(int i=0;i<10;++i)dsp.process(a.data(),48000,2,48000,0);
    std::fill(a.begin(),a.end(),.23f);dsp.process(a.data(),48000,2,48000,0);
    for(float v:a)if(v!=.23f)return 3;
    std::cout<<"Underwater bass "<<bass<<" treble "<<treble<<" room tail "<<tail<<"\n";
}
