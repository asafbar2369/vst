#pragma once
// Roland JD-800 jack board, DAC to output jacks.
// Source: JD-800 Service Notes, First Edition, Apr. 1991, page 25 (jack board circuit
// diagram), parts list pages 14-15, block diagram page 16, main board page 18.
// Derivation, evidence and simulations: Docs/Analog/JD-800-jack-board.md,
// Tools/jackboard.py and Tools/spice.
//
// Path per channel (Mix L shown; the other three channels are identical):
//   IC11 PCM61 -> IC12a 5532 I/V -> R99 -> IC13 74HC4051 X4 -> R90 + C43 hold
//   -> IC5b follower -> R89 -> LC1 (4502-069) -> IC4b EQ -> IC3a sum -> VOLUME
//   -> IC2a -> R13, C54, R1, C2, R2 -> JK2.
// Direct L ends after IC4b's twin IC6b: R66, C56, R5, C4, R6 -> JK4.
// Phones L leaves VOLUME through R27, R16 into IC1a 5218 (R15 || C7), then C52, R9, R10 -> JK1.
//
// Not modelled because the values are not published: the LC1..LC4 filter modules
// (a short here), the FL EMI filters, the demultiplexer timing (the acquisition
// window is a parameter), the DAC's own errors and the inter-channel skew.
// The response is normalised to unity, non-inverted, at 1 kHz.
#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace jd {

// Values from page 25.
struct JackBoardParts{
    double R99=100,R90=100,C43=3.9e-9;
    double ron=45;   // TI CD74HC4051 typ, +/-4.5 V supply. The board's TC74HC4051 sheet was not obtained.
    double R89=3.3e3,R88=4.7e3,R85=15e3,R87=10e3,C41=470e-12,R84=39e3,C42=.1e-6,R86=39e3;
    double R31=10e3,R29=10e3,C13=470e-12,R22=10e3,R21=10e3,C9=470e-12;
    double R13=680,C54=10e-6,R1=100e3,C2=1e-9,R2=1e3;
    double R66=680,C56=10e-6,R5=100e3,C4=1e-9,R6=1e3;
    double R27=3.3e3,R16=6.8e3,R15=33e3,C7=470e-12,C52=10e-6,R9=100e3,R10=100;
};

struct JackBoard {
    using C=std::complex<double>;
    enum Path{mixOut,directOut,phones};
    static constexpr double pi=3.14159265358979323846;
    // X2 28.224 MHz clocks IC21/IC22 (p.18); 640 clocks per 44.1 kHz frame.
    static constexpr double dacRate=28.224e6/640.;
    using Parts=JackBoardParts;
    // IC4b: R89 into the LC termination (R88, R85, R87+C41), feedback R86 + (R84 || C42).
    static C eq(C s,const Parts& p){
        const C yin=1./p.R85+s*p.C41/(1.+s*p.R87*p.C41);
        const C zf=p.R86+p.R84/(1.+s*p.R84*p.C42);
        return -yin*zf/(1.+p.R89*(1./p.R88+yin));
    }
    // IC3a (R31; R29 || C13) and IC2a (R22; R21 || C9). VOLUME at maximum puts the wiper on IC3a's output.
    static C mixAmps(C s,const Parts& p){
        return (p.R29/(1.+s*p.R29*p.C13)/p.R31)*(p.R21/(1.+s*p.R21*p.C9)/p.R22);
    }
    // IC3a, then VOLUME at maximum, then IC1a (R27 + R16 in; R15 || C7 feedback).
    static C phonesAmps(C s,const Parts& p){
        return (p.R29/(1.+s*p.R29*p.C13)/p.R31)*(p.R15/(1.+s*p.R15*p.C7)/(p.R27+p.R16));
    }
    // IC1a -> C52 -> node (R9 to ground) -> R10 -> headphones.
    static C phonesNet(C s,const Parts& p,double load){
        const C node=1./(1./p.R9+1./(p.R10+load));
        return node/(1./(s*p.C52)+node)*load/(p.R10+load);
    }
    // Op-amp -> ra -> ca -> node (rb, cb to ground) -> rc -> load.
    static C outNet(C s,double ra,double ca,double rb,double cb,double rc,double load){
        const C node=1./(1./rb+s*cb+1./(rc+load));
        return node/(ra+1./(s*ca)+node)*load/(rc+load);
    }
    // From the hold capacitor buffer to the jack, with the LC module shorted.
    // 'load' is the jack's load in ohms: about 10k for a line input, 32-600 for headphones.
    static C analog(Path path,double hz,const Parts& p={},double load=10e3){
        const C s(0.,2*pi*hz);
        if(path==phones)return eq(s,p)*phonesAmps(s,p)*phonesNet(s,p,load);
        return path==mixOut?eq(s,p)*mixAmps(s,p)*outNet(s,p.R13,p.C54,p.R1,p.C2,p.R2,load)
                           :eq(s,p)*outNet(s,p.R66,p.C56,p.R5,p.C4,p.R6,load);
    }
    // Hold capacitor: each 44.1 kHz frame the switch connects C43 to the I/V output for
    // 'window' seconds through R99 + Ron + R90, then holds for the rest of the frame.
    static C sampleHold(double hz,double window,const Parts& p={}){
        const double a=std::exp(-window/((p.R99+p.ron+p.R90)*p.C43)),w=2*pi*hz/dacRate;
        const double x=pi*hz/dacRate,sinc=x>1e-12?std::sin(x)/x:1.;
        return (1.-a)/(1.-a*std::polar(1.,-w))*sinc*std::polar(1.,-.5*w);
    }
    // Board response from the DAC word to the jack, non-inverted, unity at 1 kHz.
    static C response(Path path,double hz,double window,const Parts& p={},double load=10e3){
        return -analog(path,hz,p,load)/std::abs(analog(path,1000.,p,load))*sampleHold(hz,window,p);
    }
};

// Real-time model at the host rate. The low shelf (C42) and the output coupling
// high-pass (C54, C56 or C52) are first-order bilinear sections. The rest of the response,
// sample-and-hold, zero-order hold and the HF shelf and op-amp poles, is a short FIR
// fitted by complex least squares to response() divided by those two sections, so
// magnitude and phase follow the circuit from 5 Hz to 20 kHz.
class JackBoardFilter{
public:
    JackBoardFilter(){prepare(48000.,JackBoard::mixOut);}
    // The window cannot exceed a quarter frame: IC13 serves four outputs in turn.
    static constexpr double defaultWindow=1./(4.*JackBoard::dacRate);
    void prepare(double rate,JackBoard::Path p,double window=defaultWindow,double load=10e3){
        fs=rate;path=p;
        const bool low=rate<=50000.;
        taps=low?32:rate<=200000.?32:64;delay=low?12:rate<=200000.?8:16;
        designLowFrequency(load);
        designFir(window,load);
        reset();
    }
    void reset(){
        std::fill(hist.begin(),hist.end(),0.f);pos=0;
        shelf.reset();highpass.reset();
    }
    float process(float x){
        hist[size_t(pos)]=x;
        double y=0;
        for(int k=0,i=pos;k<taps;++k,i=i==0?taps-1:i-1)y+=fir[size_t(k)]*hist[size_t(i)];
        pos=pos+1==taps?0:pos+1;
        return float(highpass.process(shelf.process(y)));
    }
    int latency() const{return delay;}
    // Response of the realised filter with the reported latency removed.
    std::complex<double> response(double hz) const{
        const double w=2*JackBoard::pi*hz/fs;
        std::complex<double> h=0;
        for(int k=0;k<taps;++k)h+=fir[size_t(k)]*std::polar(1.,-w*k);
        return h*shelf.response(w)*highpass.response(w)*std::polar(1.,w*delay);
    }
private:
    struct FirstOrder{
        double b0=1,b1=0,a1=0,x1=0,y1=0;
        void reset(){x1=y1=0;}
        double process(double x){const double y=b0*x+b1*x1-a1*y1;x1=x;y1=y;return y;}
        std::complex<double> response(double w) const{
            const auto z=std::polar(1.,-w);return (b0+b1*z)/(1.+a1*z);}
        // H(s) = (n0 + n1 s) / (d0 + d1 s), bilinear with s = k (1 - z^-1) / (1 + z^-1).
        void set(double n0,double n1,double d0,double d1,double k){
            const double a0=d0+d1*k;b0=(n0+n1*k)/a0;b1=(n0-n1*k)/a0;a1=(d0-d1*k)/a0;}
    };
    void designLowFrequency(double load){
        const JackBoard::Parts p;
        // Zf / R86 = ((R84+R86) + s R84 R86 C42) / (R86 (1 + s R84 C42)): 2 at DC, 1 above.
        const double wp=1./(p.R84*p.C42),wz=(p.R84+p.R86)/(p.R84*p.R86*p.C42),w0=std::sqrt(wp*wz);
        shelf.set(p.R84+p.R86,p.R84*p.R86*p.C42,p.R86,p.R86*p.R84*p.C42,w0/std::tan(w0/(2*fs)));
        const bool mix=path==JackBoard::mixOut;
        const double ra=mix?p.R13:p.R66,ca=mix?p.C54:p.C56,rb=mix?p.R1:p.R5,rc=mix?p.R2:p.R6;
        const double tau=path==JackBoard::phones?p.C52/(1./p.R9+1./(p.R10+load)):ca*(ra+1./(1./rb+1./(rc+load)));
        highpass.set(0,tau,1,tau,2*fs);
    }
    // Minimise sum w(f) |sum_k h_k e^{-jwk} - T(f) e^{-jwD}|^2 over 2048 frequencies.
    void designFir(double window,double load){
        const int bins=2048,n=taps;
        std::vector<double> g(size_t(2*n),0.),r(size_t(n),0.);
        for(int b=0;b<bins;++b){
            const double hz=(b+.5)/bins*fs*.5,w=2*JackBoard::pi*hz/fs;
            const double weight=hz<=20000.?1.:.003;
            const auto t=JackBoard::response(path,hz,window,{},load)/(shelf.response(w)*highpass.response(w))
                         *std::polar(1.,-w*delay);
            for(int d=0;d<n;++d)g[size_t(d)]+=weight*std::cos(w*d);
            for(int k=0;k<n;++k)r[size_t(k)]+=weight*(t*std::polar(1.,w*k)).real();
        }
        // Toeplitz normal equations, Cholesky.
        std::vector<double> a(size_t(n*n));
        for(int i=0;i<n;++i)for(int j=0;j<n;++j)a[size_t(i*n+j)]=g[size_t(std::abs(i-j))];
        for(int i=0;i<n;++i)a[size_t(i*n+i)]*=1.+1e-12;
        for(int j=0;j<n;++j){
            double d=a[size_t(j*n+j)];
            for(int k=0;k<j;++k)d-=a[size_t(j*n+k)]*a[size_t(j*n+k)];
            a[size_t(j*n+j)]=std::sqrt(d);
            for(int i=j+1;i<n;++i){
                double v=a[size_t(i*n+j)];
                for(int k=0;k<j;++k)v-=a[size_t(i*n+k)]*a[size_t(j*n+k)];
                a[size_t(i*n+j)]=v/a[size_t(j*n+j)];
            }
        }
        std::vector<double> y(size_t(n),0.);
        for(int i=0;i<n;++i){double v=r[size_t(i)];for(int k=0;k<i;++k)v-=a[size_t(i*n+k)]*y[size_t(k)];y[size_t(i)]=v/a[size_t(i*n+i)];}
        for(int i=n-1;i>=0;--i){double v=y[size_t(i)];for(int k=i+1;k<n;++k)v-=a[size_t(k*n+i)]*fir[size_t(k)];fir[size_t(i)]=v/a[size_t(i*n+i)];}
        for(int k=n;k<maxTaps;++k)fir[size_t(k)]=0;
    }
    static constexpr int maxTaps=64;
    double fs=48000;JackBoard::Path path=JackBoard::mixOut;
    int taps=32,delay=12,pos=0;
    std::array<double,maxTaps> fir{};
    std::array<float,maxTaps> hist{};
    FirstOrder shelf,highpass;
};

}  // namespace jd
