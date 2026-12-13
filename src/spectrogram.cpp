#include "spectrogram.hpp"
#include <png.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
constexpr int left = 90, top = 76, rows = 620, cols = Spectrogram::plotWidth;
constexpr int width = left + cols + 30, height = top + rows + 66;
using RGB = std::array<unsigned char, 3>;
constexpr RGB ink{228,231,234}, muted{157,172,192}, base{13,16,24};
constexpr std::array<RGB, 7> palette{{
    {8,10,19},{19,24,55},{44,44,114},{101,59,163},
    {207,74,122},{254,150,72},{255,242,178}
}};

RGB mix(RGB a, RGB b, double t) {
    for (int i=0; i<3; ++i) a[i] = static_cast<unsigned char>(a[i] + t * (b[i] - a[i]) + 0.5);
    return a;
}

RGB color(double power) {
    if (power <= 1e-9) return palette.front();
    if (power >= 1) return palette.back();
    const double u = (90 + 10 * std::log10(power)) / 15;
    const int i = std::clamp(int(u), 0, 5);
    return mix(palette[i], palette[i+1], u-i);
}

// Five-bit rows for a small, platform-independent axis font.
using Glyph = std::array<int,7>;
Glyph glyph(char c) {
    static constexpr Glyph digits[] = {
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
        {14,17,17,15,1,2,12}};
    if (c >= '0' && c <= '9') return digits[c-'0'];
    switch (c) {
        case 'A': return {14,17,17,31,17,17,17};
        case 'B': return {30,17,17,30,17,17,30};
        case 'C': return {15,16,16,16,16,16,15};
        case 'D': return {30,17,17,17,17,17,30};
        case 'E': return {31,16,16,30,16,16,31};
        case 'F': return {31,16,16,30,16,16,16};
        case 'G': return {15,16,16,23,17,17,15};
        case 'H': return {17,17,17,31,17,17,17};
        case 'S': return {15,16,16,14,1,1,30};
        case 'T': return {31,4,4,4,4,4,4};
        case 'Z': return {31,1,2,4,8,16,31};
        case '-': return {0,0,0,14,0,0,0};
        case '.': return {0,0,0,0,0,6,6};
        case '/': return {1,1,2,4,8,16,16};
        default: return {};
    }
}

struct Canvas {
    std::vector<RGB> data = std::vector<RGB>(width * height, base);
    RGB& pixel(int x, int y) { return data[y * width + x]; }
    void text(int x, int y, const std::string& word, RGB c) {
        for (char ch : word) {
            if (x + 10 > width) break;
            auto mask = glyph(ch);
            for (int r=0; r<14; ++r)
                for (int k=0; k<10; ++k)
                    if (x+k>=0 && y+r>=0 && y+r<height && (mask[r/2] & (16 >> (k/2))))
                        pixel(x+k,y+r) = c;
            x += 12;
        }
    }
    void write(const std::string& path, bool fast) {
        static_assert(sizeof(RGB)==3, "Packed RGB required");
        png_image image{};
        image.version = PNG_IMAGE_VERSION;
        image.width = width;
        image.height = height;
        image.format = PNG_FORMAT_RGB;
        if (fast) image.flags |= PNG_IMAGE_FLAG_FAST;
        if (!png_image_write_to_file(&image,path.c_str(),0,data.data(),0,nullptr)) {
            std::string message = image.message;
            png_image_free(&image);
            throw std::runtime_error("PNG write failed: " + message);
        }
        png_image_free(&image);
    }
};

struct Band {
    int first, last;
    double fraction;
    double sample(const std::vector<double>& frame) const {
        if (first == last) return frame[first];
        if (fraction < 0) return *std::max_element(frame.begin()+first, frame.begin()+last+1);
        return frame[first] + fraction * (frame[last] - frame[first]);
    }
};

std::string fixed(double value, int decimals) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(decimals) << value;
    return stream.str();
}
} // namespace

void Spectrogram::generateSpectrogram(const std::vector<std::vector<double>>& data,
                                      const std::string& output, int rate,
                                      const Config& cfg) const {
    if (data.empty() || data.front().size()<2 || rate<=0 || !(cfg.min_freq > 0)
        || !(cfg.max_freq > cfg.min_freq) || cfg.max_freq > rate * 0.5)
        throw std::invalid_argument("Invalid spectrum dimensions or frequency range");
    const int nyquist = int(data.front().size())-1;
    const double span = std::log2(cfg.max_freq) - std::log2(cfg.min_freq);
    if (!(span > 0)) throw std::invalid_argument("Frequency range too narrow");
    auto binAt = [&](double y) {
        auto freq = cfg.max_freq * std::exp2(-span * y / (rows-1));
        return std::clamp(freq * 2 * nyquist / rate, 0.0, double(nyquist));
    };
    std::array<Band,rows> bands{};
    for (int y=0; y<rows; ++y) {
        double bin = binAt(y);
        int lo = int(std::ceil(binAt(y+0.5))), hi = int(std::floor(binAt(y-0.5)));
        // Pool wide rows to keep narrow peaks. Interpolate where the display
        // has more rows than there are independent frequency bins.
        if (hi > lo) bands[y] = {lo, hi, -1};
        else bands[y] = {int(bin), std::min(int(bin)+1,nyquist), bin-int(bin)};
    }
    Canvas canvas;
    for (std::size_t i=0; i<data.size(); ++i) {
        if (data[i].size()!=data.front().size()) throw std::invalid_argument("Uneven FFT bins");
        int x0 = left + int(i*cols/data.size()), x1 = left + int((i+1)*cols/data.size());
        for (int y=0; y<rows; ++y) {
            RGB c = color(bands[y].sample(data[i]));
            std::fill_n(&canvas.pixel(x0,top+y),x1-x0,c);
        }
    }

    // Keep pitch labels legible over both narrow and full-band views.
    constexpr const char* names[] = {"C","","D","","E","F","","G","","A","","B"};
    int prev = -100;
    for (int midi=132; midi>=0; --midi) {
        auto key = midi % 12;
        if (!*names[key] || (span > 1.9 && key!=0 && key!=9) || (span>7.5 && key!=0)) continue;
        double freq = 440.0 * std::exp2((midi-69)/12.0);
        if (freq < cfg.min_freq || freq > cfg.max_freq) continue;
        int y = top + int(std::lround((rows-1)*(std::log2(cfg.max_freq)-std::log2(freq))/span));
        if (y-prev < 21) continue;
        prev = y;
        std::string label = names[key] + std::to_string(midi/12-1);
        canvas.text(left-20-int(label.size())*12,y-7,label,key==0?ink:muted);
        for (int x=left; x<left+cols; ++x)
            if ((x-left)%8 < 4) canvas.pixel(x,y)=mix(canvas.pixel(x,y),ink,0.22);
    }

    canvas.text(left,31,std::to_string(rate)+" HZ  /  "+std::to_string(nyquist*2)+" FFT",ink);
    canvas.text(left+395,31,fixed(cfg.min_freq,1)+" - "+fixed(cfg.max_freq,1)+" HZ",muted);
    canvas.text(left+cols-453,31,"-90",muted);
    for (int x=0;x<308;++x) {
        auto c=color(std::pow(10.0,-9.0+x*9.0/307));
        for (int y=32;y<44;++y) canvas.pixel(left+cols-400+x,y)=c;
    }
    canvas.text(left+cols-70,31,"0 DBFS",ink);
    double duration=cfg.duration>0?cfg.duration:double(data.size())/cfg.samples_per_sec;
    for (int k=0; k<=8; ++k) {
        int x=left+(cols-1)*k/8;
        for (int y=top+rows+3;y<top+rows+12;++y) canvas.pixel(x,y)=muted;
        auto label=fixed(cfg.start_time+duration*k/8,duration<1?3:2)+" S";
        canvas.text(std::min(x-int(label.size())*6,width-12-int(label.size())*12),
                    top+rows+24,label,muted);
    }
    canvas.write(output, cfg.fast_png);
}
