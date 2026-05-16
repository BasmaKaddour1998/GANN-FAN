/*
 ██████╗  █████╗ ███╗   ██╗███╗   ██╗    ███████╗ █████╗ ███╗   ██╗
██╔════╝ ██╔══██╗████╗  ██║████╗  ██║    ██╔════╝██╔══██╗████╗  ██║
██║  ███╗███████║██╔██╗ ██║██╔██╗ ██║    █████╗  ███████║██╔██╗ ██║
██║   ██║██╔══██║██║╚██╗██║██║╚██╗██║    ██╔══╝  ██╔══██║██║╚██╗██║
╚██████╔╝██║  ██║██║ ╚████║██║ ╚████║    ██║     ██║  ██║██║ ╚████║
 ╚═════╝ ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝  ╚═══╝   ╚═╝     ╚═╝  ╚═╝╚═╝  ╚═══╝

   ╔══════════════════════════════════════════════════════════════╗
   ║          GANN FAN TRADING STRATEGY ENGINE v3.0              ║
   ║          Author: Professional Quant Trading System          ║
   ║          Strategy: W.D. Gann Fan Lines + Multi-Filter       ║
   ╚══════════════════════════════════════════════════════════════╝

   ► خطوط Gann Fan الكاملة (9 زوايا)
   ► فلتر RSI + ATR + Volume
   ► إدارة رأس المال الديناميكية
   ► Stop Loss / Take Profit تلقائي
   ► تحليل الاتجاه متعدد الإطارات الزمنية
*/

#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <string>
#include <iomanip>
#include <numeric>
#include <map>
#include <functional>
#include <cassert>
#include <deque>
#include <sstream>

// ═══════════════════════════════════════════════════════════════
//  CONSTANTS & CONFIGURATION
// ═══════════════════════════════════════════════════════════════

namespace GannConfig {
    // === Gann Fan Angles (degrees → price/time ratios) ===
    // الزاوية الرئيسية 1x1 = 45 درجة (الأقوى)
    constexpr double ANGLE_8x1   = 82.5;   // 8:1  - أقوى خط صاعد
    constexpr double ANGLE_4x1   = 75.96;  // 4:1
    constexpr double ANGLE_3x1   = 71.57;  // 3:1
    constexpr double ANGLE_2x1   = 63.43;  // 2:1
    constexpr double ANGLE_1x1   = 45.0;   // 1:1  ← الخط الأم (أهم خط)
    constexpr double ANGLE_1x2   = 26.57;  // 1:2
    constexpr double ANGLE_1x3   = 18.43;  // 1:3
    constexpr double ANGLE_1x4   = 14.04;  // 1:4
    constexpr double ANGLE_1x8   = 7.13;   // 1:8  - أضعف خط

    // Fan ratios (price units per time unit)
    constexpr double RATIO_8x1   = 8.0;
    constexpr double RATIO_4x1   = 4.0;
    constexpr double RATIO_3x1   = 3.0;
    constexpr double RATIO_2x1   = 2.0;
    constexpr double RATIO_1x1   = 1.0;
    constexpr double RATIO_1x2   = 0.5;
    constexpr double RATIO_1x3   = 0.333;
    constexpr double RATIO_1x4   = 0.25;
    constexpr double RATIO_1x8   = 0.125;

    // === RSI Settings ===
    constexpr int    RSI_PERIOD      = 14;
    constexpr double RSI_OVERBOUGHT  = 70.0;
    constexpr double RSI_OVERSOLD    = 30.0;
    constexpr double RSI_BULL_ZONE   = 50.0;  // فوق 50 = صعودي

    // === ATR Settings ===
    constexpr int    ATR_PERIOD      = 14;
    constexpr double SL_ATR_MULT     = 2.0;   // Stop Loss = 2x ATR
    constexpr double TP_ATR_MULT     = 4.0;   // Take Profit = 4x ATR (نسبة 1:2)

    // === Volume Filter ===
    constexpr int    VOL_MA_PERIOD   = 20;
    constexpr double VOL_SPIKE_MULT  = 1.5;   // حجم أعلى 1.5x المتوسط

    // === Risk Management ===
    constexpr double RISK_PER_TRADE  = 0.02;  // 2% مخاطرة لكل صفقة
    constexpr double MAX_DRAWDOWN    = 0.15;  // أقصى خسارة 15%
    constexpr double INITIAL_CAPITAL = 10000.0;

    // === Trend Filter ===
    constexpr int    TREND_EMA_FAST  = 21;
    constexpr int    TREND_EMA_SLOW  = 55;
    constexpr int    TREND_EMA_200   = 200;

    // === Pivot Detection ===
    constexpr int    PIVOT_LOOKBACK  = 5;     // بحث عن القمم/القيعان

    // === Gann Scale ===
    constexpr double GANN_SCALE      = 0.0001;   // مقياس التحويل (يمكن ضبطه)
}

// ═══════════════════════════════════════════════════════════════
//  DATA STRUCTURES
// ═══════════════════════════════════════════════════════════════

struct Candle {
    double open, high, low, close, volume;
    long long timestamp;  // Unix timestamp

    Candle(double o, double h, double l, double c, double v = 0, long long t = 0)
        : open(o), high(h), low(l), close(c), volume(v), timestamp(t) {}
};

struct GannLine {
    std::string name;      // e.g. "1x1", "2x1"
    double angle;          // degrees
    double ratio;          // price/time ratio
    double pivot_price;    // نقطة الارتكاز
    int    pivot_bar;      // شريط الارتكاز
    bool   is_bullish;     // صاعد أم هابط

    // احسب سعر الخط عند شريط معين
    double priceAt(int bar) const {
        int dt = bar - pivot_bar;
        if (dt < 0) return NAN;
        double price_move = ratio * GannConfig::GANN_SCALE * dt;
        return is_bullish ? pivot_price + price_move : pivot_price - price_move;
    }

    // هل السعر قريب من الخط؟ (tolerance = نسبة مئوية)
    bool isNear(double price, int bar, double tolerance = 0.01) const {
        double line_price = priceAt(bar);
        if (std::isnan(line_price)) return false;
        return std::abs(price - line_price) / line_price < tolerance;
    }
};

struct GannFan {
    double pivot_price;
    int    pivot_bar;
    bool   is_bullish;
    std::vector<GannLine> lines;

    void build() {
        lines.clear();
        struct FanDef { const char* name; double ratio; double angle; };
        std::vector<FanDef> defs = {
            {"8x1", GannConfig::RATIO_8x1, GannConfig::ANGLE_8x1},
            {"4x1", GannConfig::RATIO_4x1, GannConfig::ANGLE_4x1},
            {"3x1", GannConfig::RATIO_3x1, GannConfig::ANGLE_3x1},
            {"2x1", GannConfig::RATIO_2x1, GannConfig::ANGLE_2x1},
            {"1x1", GannConfig::RATIO_1x1, GannConfig::ANGLE_1x1},  // ★ الأهم
            {"1x2", GannConfig::RATIO_1x2, GannConfig::ANGLE_1x2},
            {"1x3", GannConfig::RATIO_1x3, GannConfig::ANGLE_1x3},
            {"1x4", GannConfig::RATIO_1x4, GannConfig::ANGLE_1x4},
            {"1x8", GannConfig::RATIO_1x8, GannConfig::ANGLE_1x8},
        };
        for (auto& d : defs) {
            GannLine gl;
            gl.name        = d.name;
            gl.angle       = d.angle;
            gl.ratio       = d.ratio;
            gl.pivot_price = pivot_price;
            gl.pivot_bar   = pivot_bar;
            gl.is_bullish  = is_bullish;
            lines.push_back(gl);
        }
    }
};

struct Pivot {
    int    bar;
    double price;
    bool   is_high;  // true=قمة, false=قاع
};

enum class SignalType { NONE, BUY, SELL };
enum class TrendDir   { BULLISH, BEARISH, SIDEWAYS };

struct Signal {
    SignalType type;
    int        bar;
    double     entry_price;
    double     stop_loss;
    double     take_profit;
    double     lot_size;
    std::string gann_line;   // الخط الذي أعطى الإشارة
    std::string reason;      // سبب الإشارة
    double      confidence;  // قوة الإشارة 0-100
};

struct TradeResult {
    Signal  signal;
    double  exit_price;
    int     exit_bar;
    double  pnl;
    double  pnl_pct;
    bool    is_open;
    std::string exit_reason;  // SL / TP / Signal
};

// ═══════════════════════════════════════════════════════════════
//  TECHNICAL INDICATORS ENGINE
// ═══════════════════════════════════════════════════════════════

class Indicators {
public:
    // ─── EMA ────────────────────────────────────────────────────
    static std::vector<double> ema(const std::vector<double>& data, int period) {
        std::vector<double> result(data.size(), NAN);
        if ((int)data.size() < period) return result;
        double k = 2.0 / (period + 1);
        // أول قيمة = SMA
        double sma = 0;
        for (int i = 0; i < period; ++i) sma += data[i];
        sma /= period;
        result[period - 1] = sma;
        for (int i = period; i < (int)data.size(); ++i) {
            result[i] = data[i] * k + result[i-1] * (1 - k);
        }
        return result;
    }

    // ─── ATR ────────────────────────────────────────────────────
    static std::vector<double> atr(const std::vector<Candle>& candles, int period) {
        std::vector<double> result(candles.size(), NAN);
        if ((int)candles.size() < period + 1) return result;

        auto tr_val = [&](int i) {
            double hl = candles[i].high - candles[i].low;
            double hpc = std::abs(candles[i].high - candles[i-1].close);
            double lpc = std::abs(candles[i].low  - candles[i-1].close);
            return std::max({hl, hpc, lpc});
        };

        // أول ATR = متوسط أول N قيم TR
        double sum = 0;
        for (int i = 1; i <= period; ++i) sum += tr_val(i);
        result[period] = sum / period;

        for (int i = period + 1; i < (int)candles.size(); ++i) {
            result[i] = (result[i-1] * (period - 1) + tr_val(i)) / period;
        }
        return result;
    }

    // ─── RSI ────────────────────────────────────────────────────
    static std::vector<double> rsi(const std::vector<double>& close, int period) {
        std::vector<double> result(close.size(), NAN);
        if ((int)close.size() < period + 1) return result;

        double avg_gain = 0, avg_loss = 0;
        for (int i = 1; i <= period; ++i) {
            double diff = close[i] - close[i-1];
            if (diff > 0) avg_gain += diff;
            else          avg_loss -= diff;
        }
        avg_gain /= period;
        avg_loss /= period;

        auto rs_to_rsi = [](double g, double l) {
            if (l == 0) return 100.0;
            return 100.0 - (100.0 / (1.0 + g/l));
        };

        result[period] = rs_to_rsi(avg_gain, avg_loss);

        for (int i = period + 1; i < (int)close.size(); ++i) {
            double diff = close[i] - close[i-1];
            double gain = std::max(diff, 0.0);
            double loss = std::max(-diff, 0.0);
            avg_gain = (avg_gain * (period - 1) + gain) / period;
            avg_loss = (avg_loss * (period - 1) + loss) / period;
            result[i] = rs_to_rsi(avg_gain, avg_loss);
        }
        return result;
    }

    // ─── Simple Moving Average ───────────────────────────────────
    static std::vector<double> sma(const std::vector<double>& data, int period) {
        std::vector<double> result(data.size(), NAN);
        for (int i = period - 1; i < (int)data.size(); ++i) {
            double sum = 0;
            for (int j = i - period + 1; j <= i; ++j) sum += data[j];
            result[i] = sum / period;
        }
        return result;
    }

    // ─── Volume Moving Average ───────────────────────────────────
    static std::vector<double> volume_ma(const std::vector<Candle>& c, int p) {
        std::vector<double> vols(c.size());
        for (int i = 0; i < (int)c.size(); ++i) vols[i] = c[i].volume;
        return sma(vols, p);
    }
};

// ═══════════════════════════════════════════════════════════════
//  PIVOT DETECTOR
// ═══════════════════════════════════════════════════════════════

class PivotDetector {
public:
    static std::vector<Pivot> detect(const std::vector<Candle>& candles, int lookback = 5) {
        std::vector<Pivot> pivots;
        int n = (int)candles.size();
        for (int i = lookback; i < n - lookback; ++i) {
            // فحص قمة (Swing High)
            bool is_high = true;
            for (int j = i - lookback; j <= i + lookback; ++j) {
                if (j == i) continue;
                if (candles[j].high >= candles[i].high) { is_high = false; break; }
            }
            if (is_high) {
                pivots.push_back({i, candles[i].high, true});
                continue;
            }
            // فحص قاع (Swing Low)
            bool is_low = true;
            for (int j = i - lookback; j <= i + lookback; ++j) {
                if (j == i) continue;
                if (candles[j].low <= candles[i].low) { is_low = false; break; }
            }
            if (is_low) {
                pivots.push_back({i, candles[i].low, false});
            }
        }
        return pivots;
    }

    // أحدث قمة
    static Pivot lastHigh(const std::vector<Pivot>& pivots) {
        for (int i = (int)pivots.size()-1; i >= 0; --i)
            if (pivots[i].is_high) return pivots[i];
        return {0, 0, true};
    }

    // أحدث قاع
    static Pivot lastLow(const std::vector<Pivot>& pivots) {
        for (int i = (int)pivots.size()-1; i >= 0; --i)
            if (!pivots[i].is_high) return pivots[i];
        return {0, 0, false};
    }
};

// ═══════════════════════════════════════════════════════════════
//  TREND ANALYZER
// ═══════════════════════════════════════════════════════════════

class TrendAnalyzer {
public:
    static TrendDir analyze(
        const std::vector<double>& ema_fast,
        const std::vector<double>& ema_slow,
        const std::vector<double>& ema_200,
        int bar)
    {
        if (bar < 0 || bar >= (int)ema_fast.size()) return TrendDir::SIDEWAYS;

        bool f_valid = !std::isnan(ema_fast[bar]);
        bool s_valid = !std::isnan(ema_slow[bar]);
        bool l_valid = !std::isnan(ema_200[bar]);

        if (f_valid && s_valid && l_valid) {
            if (ema_fast[bar] > ema_slow[bar] && ema_slow[bar] > ema_200[bar])
                return TrendDir::BULLISH;
            if (ema_fast[bar] < ema_slow[bar] && ema_slow[bar] < ema_200[bar])
                return TrendDir::BEARISH;
        } else if (f_valid && s_valid) {
            if (ema_fast[bar] > ema_slow[bar]) return TrendDir::BULLISH;
            if (ema_fast[bar] < ema_slow[bar]) return TrendDir::BEARISH;
        }
        return TrendDir::SIDEWAYS;
    }
};

// ═══════════════════════════════════════════════════════════════
//  RISK MANAGER
// ═══════════════════════════════════════════════════════════════

class RiskManager {
    double capital_;
    double initial_capital_;
    double peak_capital_;
public:
    RiskManager(double cap)
        : capital_(cap), initial_capital_(cap), peak_capital_(cap) {}

    double capital() const { return capital_; }

    // احسب حجم الصفقة بناءً على المخاطرة
    double calcLotSize(double entry, double stop_loss) const {
        if (std::abs(entry - stop_loss) < 1e-9) return 0;
        double risk_amount = capital_ * GannConfig::RISK_PER_TRADE;
        double risk_per_unit = std::abs(entry - stop_loss);
        return risk_amount / risk_per_unit;
    }

    // تحديث رأس المال
    void updateCapital(double pnl) {
        capital_ += pnl;
        peak_capital_ = std::max(peak_capital_, capital_);
    }

    // فحص الحد الأقصى للخسارة
    bool isMaxDrawdownHit() const {
        double drawdown = (peak_capital_ - capital_) / peak_capital_;
        return drawdown >= GannConfig::MAX_DRAWDOWN;
    }

    double drawdown() const {
        return (peak_capital_ - capital_) / peak_capital_;
    }

    double roi() const {
        return (capital_ - initial_capital_) / initial_capital_ * 100.0;
    }
};

// ═══════════════════════════════════════════════════════════════
//  GANN FAN STRATEGY ENGINE  ← القلب الرئيسي
// ═══════════════════════════════════════════════════════════════

class GannFanStrategy {
    std::vector<Candle>  candles_;
    RiskManager          risk_;

    // Indicators
    std::vector<double>  closes_;
    std::vector<double>  atr_vals_;
    std::vector<double>  rsi_vals_;
    std::vector<double>  ema_fast_;
    std::vector<double>  ema_slow_;
    std::vector<double>  ema_200_;
    std::vector<double>  vol_ma_;

    // Pivots & Fans
    std::vector<Pivot>   pivots_;
    GannFan              bull_fan_;   // مروحة صاعدة من آخر قاع
    GannFan              bear_fan_;   // مروحة هابطة من آخر قمة

    // Results
    std::vector<Signal>      signals_;
    std::vector<TradeResult> trades_;

public:
    GannFanStrategy(const std::vector<Candle>& candles, double capital = GannConfig::INITIAL_CAPITAL)
        : candles_(candles), risk_(capital)
    {
        prepare();
    }

    // ─── تحضير المؤشرات ──────────────────────────────────────────
    void prepare() {
        int n = (int)candles_.size();
        closes_.resize(n);
        for (int i = 0; i < n; ++i) closes_[i] = candles_[i].close;

        atr_vals_  = Indicators::atr(candles_, GannConfig::ATR_PERIOD);
        rsi_vals_  = Indicators::rsi(closes_,  GannConfig::RSI_PERIOD);
        ema_fast_  = Indicators::ema(closes_,  GannConfig::TREND_EMA_FAST);
        ema_slow_  = Indicators::ema(closes_,  GannConfig::TREND_EMA_SLOW);
        ema_200_   = Indicators::ema(closes_,  GannConfig::TREND_EMA_200);
        vol_ma_    = Indicators::volume_ma(candles_, GannConfig::VOL_MA_PERIOD);

        pivots_ = PivotDetector::detect(candles_, GannConfig::PIVOT_LOOKBACK);
        rebuildFans(0);
    }

    // ─── إعادة بناء المراوح ──────────────────────────────────────
    void rebuildFans(int current_bar) {
        auto last_low  = PivotDetector::lastLow(pivots_);
        auto last_high = PivotDetector::lastHigh(pivots_);

        if (last_low.bar > 0 && last_low.bar < current_bar) {
            bull_fan_.pivot_price = last_low.price;
            bull_fan_.pivot_bar   = last_low.bar;
            bull_fan_.is_bullish  = true;
            bull_fan_.build();
        }
        if (last_high.bar > 0 && last_high.bar < current_bar) {
            bear_fan_.pivot_price = last_high.price;
            bear_fan_.pivot_bar   = last_high.bar;
            bear_fan_.is_bullish  = false;
            bear_fan_.build();
        }
    }

    // ─── تشغيل الاستراتيجية الكاملة ──────────────────────────────
    void run() {
        int n = (int)candles_.size();
        int min_bar = std::max({GannConfig::ATR_PERIOD + 1,
                                GannConfig::RSI_PERIOD + 1,
                                GannConfig::TREND_EMA_SLOW,
                                GannConfig::PIVOT_LOOKBACK * 2 + 1});

        for (int i = min_bar; i < n; ++i) {
            // تحديث المراوح عند اكتشاف نقطة محورية جديدة
            bool pivot_found = false;
            for (auto& p : pivots_)
                if (p.bar == i - GannConfig::PIVOT_LOOKBACK) { pivot_found = true; break; }
            if (pivot_found) rebuildFans(i);

            if (risk_.isMaxDrawdownHit()) {
                std::cout << "[RISK] تم إيقاف التداول - تجاوز الحد الأقصى للخسارة!\n";
                break;
            }

            // توليد الإشارات
            Signal sig = generateSignal(i);
            if (sig.type != SignalType::NONE) {
                signals_.push_back(sig);
            }

            // تحديث الصفقات المفتوحة
            updateOpenTrades(i);
        }
    }

    // ─── منطق توليد الإشارة (القلب) ─────────────────────────────
    Signal generateSignal(int bar) {
        Signal sig;
        sig.type = SignalType::NONE;
        sig.bar  = bar;
        sig.confidence = 0;

        double price  = candles_[bar].close;
        double high   = candles_[bar].high;
        double low    = candles_[bar].low;
        double volume = candles_[bar].volume;

        double atr  = atr_vals_[bar];
        double rsi  = rsi_vals_[bar];
        double vma  = vol_ma_[bar];

        if (std::isnan(atr) || std::isnan(rsi)) return sig;

        TrendDir trend = TrendAnalyzer::analyze(ema_fast_, ema_slow_, ema_200_, bar);

        // ====================================================
        //  BUY SIGNAL CONDITIONS (إشارة شراء)
        // ====================================================
        if (trend == TrendDir::BULLISH || trend == TrendDir::SIDEWAYS) {
            for (auto& line : bull_fan_.lines) {
                double line_price = line.priceAt(bar);
                if (std::isnan(line_price)) continue;

                // شرط 1: السعر يلمس/يختبر خط Gann صاعد
                bool touches_line = (low <= line_price * 1.002 && high >= line_price * 0.998);

                // شرط 2: ارتداد من الخط (الشريط السابق تحت الخط، الحالي فوقه)
                double prev_price = line.priceAt(bar - 1);
                bool bounce = !std::isnan(prev_price) &&
                              candles_[bar-1].close < prev_price &&
                              price > line_price;

                if (touches_line || bounce) {
                    double confidence = 50.0;

                    // فلتر RSI: يجب ألا يكون في منطقة ذروة الشراء
                    if (rsi < GannConfig::RSI_OVERBOUGHT) confidence += 15;
                    if (rsi > GannConfig::RSI_BULL_ZONE)  confidence += 10;
                    if (rsi < GannConfig::RSI_OVERSOLD)   confidence += 20; // فرصة قوية جداً

                    // فلتر Volume: تأكيد بالحجم
                    if (!std::isnan(vma) && volume > vma * GannConfig::VOL_SPIKE_MULT)
                        confidence += 15;

                    // فلتر الاتجاه
                    if (trend == TrendDir::BULLISH) confidence += 10;

                    // قوة الخط (1x1 هو الأقوى)
                    if (line.name == "1x1")  confidence += 15;
                    else if (line.name == "2x1" || line.name == "1x2") confidence += 8;

                    if (confidence >= 60.0 && bounce) {
                        sig.type         = SignalType::BUY;
                        sig.entry_price  = price;
                        sig.stop_loss    = price - atr * GannConfig::SL_ATR_MULT;
                        sig.take_profit  = price + atr * GannConfig::TP_ATR_MULT;
                        sig.lot_size     = risk_.calcLotSize(price, sig.stop_loss);
                        sig.gann_line    = "Bullish " + line.name;
                        sig.confidence   = confidence;
                        sig.reason       = "Bounce from Gann " + line.name +
                                          " | RSI=" + std::to_string((int)rsi) +
                                          " | " + trendStr(trend);
                        return sig;
                    }
                }
            }
        }

        // ====================================================
        //  SELL SIGNAL CONDITIONS (إشارة بيع)
        // ====================================================
        if (trend == TrendDir::BEARISH || trend == TrendDir::SIDEWAYS) {
            for (auto& line : bear_fan_.lines) {
                double line_price = line.priceAt(bar);
                if (std::isnan(line_price)) continue;

                bool touches_line = (low <= line_price * 1.002 && high >= line_price * 0.998);

                double prev_price = line.priceAt(bar - 1);
                bool rejection = !std::isnan(prev_price) &&
                                 candles_[bar-1].close > prev_price &&
                                 price < line_price;

                if (touches_line || rejection) {
                    double confidence = 50.0;

                    if (rsi > GannConfig::RSI_OVERSOLD)  confidence += 15;
                    if (rsi < GannConfig::RSI_BULL_ZONE) confidence += 10;
                    if (rsi > GannConfig::RSI_OVERBOUGHT) confidence += 20;

                    if (!std::isnan(vma) && volume > vma * GannConfig::VOL_SPIKE_MULT)
                        confidence += 15;

                    if (trend == TrendDir::BEARISH) confidence += 10;

                    if (line.name == "1x1")  confidence += 15;
                    else if (line.name == "2x1" || line.name == "1x2") confidence += 8;

                    if (confidence >= 60.0 && rejection) {
                        sig.type         = SignalType::SELL;
                        sig.entry_price  = price;
                        sig.stop_loss    = price + atr * GannConfig::SL_ATR_MULT;
                        sig.take_profit  = price - atr * GannConfig::TP_ATR_MULT;
                        sig.lot_size     = risk_.calcLotSize(price, sig.stop_loss);
                        sig.gann_line    = "Bearish " + line.name;
                        sig.confidence   = confidence;
                        sig.reason       = "Rejection from Gann " + line.name +
                                          " | RSI=" + std::to_string((int)rsi) +
                                          " | " + trendStr(trend);
                        return sig;
                    }
                }
            }
        }

        return sig;  // لا إشارة
    }

    // ─── تحديث الصفقات المفتوحة ──────────────────────────────────
    void updateOpenTrades(int bar) {
        double high  = candles_[bar].high;
        double low   = candles_[bar].low;
        double close = candles_[bar].close;

        for (auto& trade : trades_) {
            if (!trade.is_open) continue;

            if (trade.signal.type == SignalType::BUY) {
                // فحص Stop Loss
                if (low <= trade.signal.stop_loss) {
                    closeTrade(trade, trade.signal.stop_loss, bar, "Stop Loss ✗");
                }
                // فحص Take Profit
                else if (high >= trade.signal.take_profit) {
                    closeTrade(trade, trade.signal.take_profit, bar, "Take Profit ✓");
                }
            } else if (trade.signal.type == SignalType::SELL) {
                if (high >= trade.signal.stop_loss) {
                    closeTrade(trade, trade.signal.stop_loss, bar, "Stop Loss ✗");
                } else if (low <= trade.signal.take_profit) {
                    closeTrade(trade, trade.signal.take_profit, bar, "Take Profit ✓");
                }
            }
        }

        // فتح صفقات جديدة
        for (auto& sig : signals_) {
            if (sig.bar == bar && sig.lot_size > 0) {
                TradeResult tr;
                tr.signal   = sig;
                tr.is_open  = true;
                tr.pnl      = 0;
                trades_.push_back(tr);
            }
        }
    }

    void closeTrade(TradeResult& trade, double exit_price, int exit_bar, const std::string& reason) {
        trade.is_open    = false;
        trade.exit_price = exit_price;
        trade.exit_bar   = exit_bar;
        trade.exit_reason = reason;

        double direction = (trade.signal.type == SignalType::BUY) ? 1.0 : -1.0;
        trade.pnl        = direction * (exit_price - trade.signal.entry_price) * trade.signal.lot_size;
        trade.pnl_pct    = trade.pnl / risk_.capital() * 100.0;

        risk_.updateCapital(trade.pnl);
    }

    // ─── تشغيل من إشارات ─────────────────────────────────────────
    void executeSignals() {
        for (auto& sig : signals_) {
            TradeResult tr;
            tr.signal  = sig;
            tr.is_open = true;
            tr.pnl     = 0;
            // في backtesting الإشارة تُفتح مباشرة
            trades_.push_back(tr);
        }
        // إغلاق الصفقات المفتوحة بسعر آخر شريط
        double last_close = candles_.back().close;
        int    last_bar   = (int)candles_.size() - 1;
        for (auto& tr : trades_) {
            if (tr.is_open) {
                closeTrade(tr, last_close, last_bar, "End of Data");
            }
        }
    }

    // ─── إحصائيات الأداء ─────────────────────────────────────────
    void printPerformance() const {
        int wins = 0, losses = 0;
        double gross_profit = 0, gross_loss = 0;
        double max_win = 0, max_loss = 0;

        for (auto& tr : trades_) {
            if (tr.is_open) continue;
            if (tr.pnl > 0) {
                wins++;
                gross_profit += tr.pnl;
                max_win = std::max(max_win, tr.pnl);
            } else {
                losses++;
                gross_loss += std::abs(tr.pnl);
                max_loss = std::max(max_loss, std::abs(tr.pnl));
            }
        }

        int total = wins + losses;
        double win_rate    = total > 0 ? (double)wins / total * 100 : 0;
        double profit_factor = gross_loss > 0 ? gross_profit / gross_loss : 0;
        double net_pnl     = gross_profit - gross_loss;

        printSeparator("═");
        printTitle("  📊  GANN FAN STRATEGY - نتائج الباكتستنج  📊");
        printSeparator("═");

        std::cout << std::fixed << std::setprecision(2);
        printRow("إجمالي الصفقات",     std::to_string(total));
        printRow("صفقات رابحة  ✓",     std::to_string(wins));
        printRow("صفقات خاسرة  ✗",     std::to_string(losses));
        printRow("نسبة الربح   %",     std::to_string((int)win_rate) + "%");
        printSeparator("─");
        printRow("إجمالي الأرباح  $",  fmtDouble(gross_profit));
        printRow("إجمالي الخسائر $",  fmtDouble(gross_loss));
        printRow("صافي الربح     $",   fmtDouble(net_pnl));
        printRow("Profit Factor",       fmtDouble(profit_factor));
        printSeparator("─");
        printRow("أكبر ربح صفقة $",    fmtDouble(max_win));
        printRow("أكبر خسارة    $",    fmtDouble(max_loss));
        printRow("رأس المال الحالي $",  fmtDouble(risk_.capital()));
        printRow("العائد على رأس المال", fmtDouble(risk_.roi()) + "%");
        printRow("أقصى Drawdown",       fmtDouble(risk_.drawdown() * 100) + "%");
        printSeparator("═");
    }

    // ─── طباعة الإشارات ──────────────────────────────────────────
    void printSignals() const {
        if (signals_.empty()) {
            std::cout << "⚠️  لم يتم توليد أي إشارات\n";
            return;
        }
        printSeparator("═");
        printTitle("  📡  GANN FAN SIGNALS  ");
        printSeparator("═");
        std::cout << std::left
                  << std::setw(6)  << "BAR"
                  << std::setw(10) << "TYPE"
                  << std::setw(12) << "ENTRY"
                  << std::setw(12) << "SL"
                  << std::setw(12) << "TP"
                  << std::setw(12) << "LOTS"
                  << std::setw(10) << "CONF%"
                  << "LINE\n";
        printSeparator("─");

        for (auto& s : signals_) {
            std::cout << std::left
                      << std::setw(6)  << s.bar
                      << std::setw(10) << (s.type == SignalType::BUY ? "▲ BUY" : "▼ SELL")
                      << std::setw(12) << std::fixed << std::setprecision(4) << s.entry_price
                      << std::setw(12) << s.stop_loss
                      << std::setw(12) << s.take_profit
                      << std::setw(12) << std::setprecision(2) << s.lot_size
                      << std::setw(10) << (int)s.confidence
                      << s.gann_line << "\n";
        }
    }

    // ─── طباعة الصفقات ───────────────────────────────────────────
    void printTrades() const {
        if (trades_.empty()) {
            std::cout << "⚠️  لا توجد صفقات\n";
            return;
        }
        printSeparator("═");
        printTitle("  💼  TRADE HISTORY  ");
        printSeparator("═");
        std::cout << std::left
                  << std::setw(8)  << "ENTRY BAR"
                  << std::setw(8)  << "EXIT BAR"
                  << std::setw(10) << "TYPE"
                  << std::setw(12) << "ENTRY"
                  << std::setw(12) << "EXIT"
                  << std::setw(12) << "PnL $"
                  << "EXIT REASON\n";
        printSeparator("─");

        for (auto& tr : trades_) {
            if (tr.is_open) continue;
            std::string sign = tr.pnl >= 0 ? "+" : "";
            std::cout << std::left << std::fixed << std::setprecision(4)
                      << std::setw(8)  << tr.signal.bar
                      << std::setw(8)  << tr.exit_bar
                      << std::setw(10) << (tr.signal.type == SignalType::BUY ? "▲ BUY" : "▼ SELL")
                      << std::setw(12) << tr.signal.entry_price
                      << std::setw(12) << tr.exit_price
                      << std::setw(12) << sign + fmtDouble(tr.pnl)
                      << tr.exit_reason << "\n";
        }
    }

    // ─── Getters ─────────────────────────────────────────────────
    const std::vector<Signal>&      getSignals() const { return signals_; }
    const std::vector<TradeResult>& getTrades()  const { return trades_; }
    const GannFan& getBullFan() const { return bull_fan_; }
    const GannFan& getBearFan() const { return bear_fan_; }

private:
    // helpers
    static std::string trendStr(TrendDir t) {
        if (t == TrendDir::BULLISH) return "BULLISH";
        if (t == TrendDir::BEARISH) return "BEARISH";
        return "SIDEWAYS";
    }
    static std::string fmtDouble(double v) {
        std::ostringstream ss;
        ss << std::fixed << std::setprecision(2) << v;
        return ss.str();
    }
    static void printSeparator(const std::string& ch) {
        for (int i = 0; i < 75; ++i) std::cout << ch;
        std::cout << "\n";
    }
    static void printTitle(const std::string& t) {
        std::cout << std::setw(40 + (int)t.size()/2) << std::right << t << "\n";
    }
    static void printRow(const std::string& key, const std::string& val) {
        std::cout << "  " << std::left << std::setw(30) << key
                  << std::right << std::setw(20) << val << "\n";
    }
};

// ═══════════════════════════════════════════════════════════════
//  GANN FAN VISUALIZER (ASCII)
// ═══════════════════════════════════════════════════════════════

class GannFanVisualizer {
public:
    static void printFanLevels(const GannFan& fan, int current_bar) {
        std::cout << "\n";
        std::cout << "  ╔══════════════════════════════════════════════╗\n";
        std::cout << "  ║  " << (fan.is_bullish ? "🔼 BULLISH" : "🔽 BEARISH")
                  << " Gann Fan @ Pivot Bar=" << fan.pivot_bar
                  << " Price=" << std::fixed << std::setprecision(4) << fan.pivot_price
                  << "  ║\n";
        std::cout << "  ╠══════════════════════════════════════════════╣\n";
        std::cout << "  ║  " << std::left
                  << std::setw(8) << "LINE"
                  << std::setw(10) << "ANGLE°"
                  << std::setw(16) << "CURRENT PRICE"
                  << "STRENGTH" << std::setw(5) << "" << "║\n";
        std::cout << "  ╠══════════════════════════════════════════════╣\n";

        for (auto& line : fan.lines) {
            double p = line.priceAt(current_bar);
            std::string strength;
            if (line.name == "1x1")       strength = "★★★★★ MASTER";
            else if (line.name == "2x1" || line.name == "1x2") strength = "★★★★  STRONG";
            else if (line.name == "3x1" || line.name == "1x3") strength = "★★★   MEDIUM";
            else if (line.name == "4x1" || line.name == "1x4") strength = "★★    WEAK";
            else                           strength = "★     MINOR";

            std::cout << "  ║  " << std::left
                      << std::setw(8) << line.name
                      << std::setw(10) << std::fixed << std::setprecision(2) << line.angle
                      << std::setw(16) << std::setprecision(4) << (std::isnan(p) ? 0.0 : p)
                      << strength << "║\n";
        }
        std::cout << "  ╚══════════════════════════════════════════════╝\n\n";
    }
};

// ═══════════════════════════════════════════════════════════════
//  DATA GENERATOR (بيانات اختبار واقعية)
// ═══════════════════════════════════════════════════════════════

std::vector<Candle> generateTestData(int n = 500) {
    std::vector<Candle> data;
    data.reserve(n);

    // محاكاة بيانات OHLCV واقعية
    double price = 1.1000;  // EUR/USD مثلاً
    double volume_base = 10000;

    // أنماط الحركة
    auto rand_move = [](double scale) {
        return (std::rand() % 1000 - 500) / 100000.0 * scale;
    };

    double trend_bias = 0;
    int    trend_dur  = 0;

    for (int i = 0; i < n; ++i) {
        // تغيير الاتجاه بشكل دوري
        if (trend_dur-- <= 0) {
            trend_bias = (std::rand() % 3 - 1) * 0.00005;  // -1, 0, +1
            trend_dur  = 20 + std::rand() % 60;
        }

        double move = rand_move(1.0) + trend_bias;
        double open  = price;
        double close = price + move;
        double spread = std::abs(move) * 0.3 + 0.0001;
        double high  = std::max(open, close) + std::abs(rand_move(0.5));
        double low   = std::min(open, close) - std::abs(rand_move(0.5));
        double vol   = volume_base * (0.5 + std::rand() % 100 / 50.0);

        // ارتداد من مستويات
        if (close < 1.08)  { move += 0.0003; trend_bias = +0.00005; }
        if (close > 1.12)  { move -= 0.0003; trend_bias = -0.00005; }

        data.emplace_back(open, high, low, close, vol, i * 3600);
        price = close;
    }
    return data;
}

// ═══════════════════════════════════════════════════════════════
//  MAIN  ← نقطة البداية
// ═══════════════════════════════════════════════════════════════

int main() {
    std::srand(42);  // seed ثابت للتكرارية

    std::cout << "\n";
    std::cout << "  ██████╗  █████╗ ███╗   ██╗███╗   ██╗    ███████╗ █████╗ ███╗  \n";
    std::cout << "  ██╔════╝██╔══██╗████╗  ██║████╗  ██║    ██╔════╝██╔══██╗████╗ \n";
    std::cout << "  ██║  ███╗███████║██╔██╗ ██║██╔██╗ ██║    █████╗  ███████║██╔██╗\n";
    std::cout << "  ██║   ██║██╔══██║██║╚██╗██║██║╚██╗██║    ██╔══╝  ██╔══██║██║╚██╗\n";
    std::cout << "  ╚██████╔╝██║  ██║██║ ╚████║██║ ╚████║    ██║     ██║  ██║██║ ╚████╗\n";
    std::cout << "   ╚═════╝ ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝  ╚═══╝   ╚═╝     ╚═╝  ╚═╝╚═╝  ╚═══╝\n";
    std::cout << "\n          ══ W.D. GANN FAN TRADING STRATEGY ENGINE v3.0 ══\n\n";

    // ─── توليد بيانات اختبار ───────────────────────────────────
    std::cout << "  ► جارٍ تحميل البيانات...\n";
    auto candles = generateTestData(500);
    std::cout << "  ► تم تحميل " << candles.size() << " شريط (OHLCV)\n\n";

    // ─── تشغيل الاستراتيجية ────────────────────────────────────
    GannFanStrategy strategy(candles, GannConfig::INITIAL_CAPITAL);

    std::cout << "  ► جارٍ تشغيل استراتيجية Gann Fan...\n";
    strategy.run();
    strategy.executeSignals();

    // ─── طباعة مستويات المروحة ────────────────────────────────
    int last_bar = (int)candles.size() - 1;
    GannFanVisualizer::printFanLevels(strategy.getBullFan(), last_bar);
    GannFanVisualizer::printFanLevels(strategy.getBearFan(), last_bar);

    // ─── طباعة الإشارات والصفقات ───────────────────────────────
    strategy.printSignals();
    strategy.printTrades();
    strategy.printPerformance();

    // ─── ملخص سريع ─────────────────────────────────────────────
    std::cout << "\n  ✅  اكتمل التحليل بنجاح!\n";
    std::cout << "  ► عدد الإشارات: " << strategy.getSignals().size() << "\n";
    std::cout << "  ► عدد الصفقات:  " << strategy.getTrades().size()  << "\n\n";

    return 0;
}

/*
 ╔══════════════════════════════════════════════════════════════════╗
 ║                  كيفية الترجمة والتشغيل                        ║
 ╠══════════════════════════════════════════════════════════════════╣
 ║  g++ -std=c++17 -O2 -Wall -o gann_fan gann_fan.cpp && ./gann_fan ║
 ╠══════════════════════════════════════════════════════════════════╣
 ║  أو باستخدام CMake:                                             ║
 ║  cmake -S . -B build && cmake --build build && ./build/gann_fan  ║
 ╚══════════════════════════════════════════════════════════════════╝

 ═══ ملخص المكونات ══════════════════════════════════════════════

 📐 GannFanStrategy   - المحرك الرئيسي للاستراتيجية
    ├── 9 خطوط Gann Fan (8x1 → 1x8) صاعدة وهابطة
    ├── كشف نقاط الارتداد والرفض من الخطوط
    └── حساب قوة الإشارة (Confidence Score)

 📊 Indicators        - مؤشرات تقنية
    ├── EMA (21, 55, 200) - فلتر الاتجاه
    ├── ATR (14)          - قياس التذبذب + حساب SL/TP
    ├── RSI (14)          - مؤشر الزخم
    └── Volume MA (20)    - تأكيد الحجم

 📍 PivotDetector     - كشف القمم والقيعان تلقائياً
 📈 TrendAnalyzer     - تحليل الاتجاه بـ 3 EMAs
 💰 RiskManager       - إدارة رأس المال (2% مخاطرة، 15% max DD)
 🖥️  GannFanVisualizer - عرض مستويات المروحة في Terminal

 ═══ قواعد الدخول ════════════════════════════════════════════════

 BUY:  ارتداد ↑ من خط Gann صاعد + RSI < 70 + Volume ↑ + EMA Bull
 SELL: رفض   ↓ من خط Gann هابط + RSI > 30 + Volume ↑ + EMA Bear

 Stop Loss  = Entry ± 2x ATR
 Take Profit = Entry ± 4x ATR  (نسبة مخاطرة/عائد = 1:2)
*/
