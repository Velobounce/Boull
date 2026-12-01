#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <random>

// Shared interval generator; state belongs to each caller.
namespace ClickTiming {
// A dispatch-time ceiling, shared by every click path of one caller. Keep
// this state across target changes and short pauses; elapsed samples expire.
template<class Clock>
class WindowBudget {
public:
    bool TryConsume(typename Clock::time_point now, int maxCps)
    {
        const auto window = std::chrono::seconds(1);
        while (m_Size > 0 && now - m_Samples[m_Head] >= window) {
            m_Head = (m_Head + 1) % m_Samples.size();
            --m_Size;
        }
        const auto limit = static_cast<std::size_t>((std::clamp)(maxCps, 1, 50));
        if (m_Size >= limit) return false;
        m_Samples[(m_Head + m_Size) % m_Samples.size()] = now;
        ++m_Size;
        return true;
    }

private:
    std::array<typename Clock::time_point, 50> m_Samples{};
    std::size_t m_Head = 0;
    std::size_t m_Size = 0;
};

// Visit every configured integer band before repeating; avoid long random
// runs around the middle of a wide range. State is local to the client.
class BandSequence {
public:
 template<class Clock,class Rng>
 typename Clock::duration Next(int minimum,int maximum,Rng& rng){
  minimum=(std::clamp)(minimum,1,50);maximum=(std::clamp)(maximum,minimum,50);
  if(minimum!=min_||maximum!=max_){min_=minimum;max_=maximum;index_=count_;remaining_=0;}
  if(remaining_<=0){
   if(index_>=count_){
    count_=max_-min_+1;
    for(int i=0;i<count_;++i)bands_[i]=min_+i;
    std::shuffle(bands_.begin(),bands_.begin()+count_,rng);index_=0;
   }
   rate_=bands_[index_++];
   remaining_=rate_*2;
  }
  --remaining_;
  return std::chrono::duration_cast<typename Clock::duration>(std::chrono::duration<double>(1.0/rate_));
 }
 void Reset(){min_=max_=0;count_=index_=remaining_=0;}
private:
 std::array<int,50> bands_{};
 int min_=0,max_=0,count_=0,index_=0,remaining_=0,rate_=1;
};

template<class TimePoint, class Duration>
TimePoint AdvanceDeadline(TimePoint deadline, TimePoint now, Duration interval)
{
    const auto next = deadline + interval;
    return next > now ? next : now + interval;
}

template<class Clock, class Rng>
typename Clock::duration Next(int minCps, int maxCps, Rng& m_Rng,
    double& m_SmoothedCps, double& m_TargetCps,
    int& m_TargetClicksRemaining, bool& m_CpsStateInitialized)
{
    minCps = (std::max)(1, minCps);
    maxCps = (std::max)(minCps, maxCps);
    const double minValue =
        static_cast<double>(minCps);

    const double maxValue =
        static_cast<double>(maxCps);

    if (minCps == maxCps)
    {
        m_SmoothedCps = minValue;
        m_TargetCps = minValue;
        m_TargetClicksRemaining = 0;
        m_CpsStateInitialized = true;

        return std::chrono::duration_cast<
            typename Clock::duration>(
            std::chrono::duration<double>(
                1.0 / minValue));
    }

    const double cpsRange =
        maxValue - minValue;

    if (!m_CpsStateInitialized ||
        m_SmoothedCps < minValue ||
        m_SmoothedCps > maxValue)
    {
        m_SmoothedCps =
            std::uniform_real_distribution<double>(
                minValue,
                maxValue)(m_Rng);

        m_TargetCps = m_SmoothedCps;
        m_TargetClicksRemaining = 0;
        m_CpsStateInitialized = true;
    }

    // Hold each band long enough for a one-second CPS counter to observe it.
    if (m_TargetClicksRemaining <= 0)
    {
        m_TargetCps = static_cast<double>(
            std::uniform_int_distribution<int>(minCps, maxCps)(m_Rng));
        const int rate = static_cast<int>(m_TargetCps);
        m_TargetClicksRemaining =
            std::uniform_int_distribution<int>(rate * 2, rate * 3)(m_Rng);
    }
    --m_TargetClicksRemaining;
    m_SmoothedCps += (m_TargetCps - m_SmoothedCps) * 0.65;

    // Pequeno drift continuo evita linhas/platôs matematicos no grafico.
    const double driftAmplitude =
        (std::max)(0.015, cpsRange * 0.005);

    m_SmoothedCps +=
        std::normal_distribution<double>(
            0.0,
            driftAmplitude)(m_Rng);

    m_SmoothedCps =
        (std::clamp)(
            m_SmoothedCps,
            minValue,
            maxValue);

    // Variacao curta por clique. Continua limitada ao Min/Max configurado.
    const double clickNoiseAmplitude =
        (std::max)(0.025, cpsRange * 0.008);

    double instantCps =
        m_SmoothedCps +
        std::normal_distribution<double>(
            0.0,
            clickNoiseAmplitude)(m_Rng);

    instantCps =
        (std::clamp)(
            instantCps,
            minValue,
            maxValue);

    return std::chrono::duration_cast<
        typename Clock::duration>(
        std::chrono::duration<double>(
            1.0 / instantCps));
}
}

