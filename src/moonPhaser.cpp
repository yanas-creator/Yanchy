/*
This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

Yanchy is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Yanchy is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Yanchy. If not, see <http://www.gnu.org/licenses/>.
*/
#include "moonPhaser.h"
#include <math.h>
#include "log.h"

static const char* TAG = "MoonPhaser";

double  deg2rad( double deg ) { return deg * M_PI / 180.0; };

int MoonPhaser::moonPhase(int year,int month,int day, int hour, int minute, int second) {  
      double ihour = hour + minute / 60.0 + second / 3600.0;
      // Julian Day (UTC) - Meeus Chapter 7
      double Y = year;
      double M = month;
      double D = day + ihour / 24.0;
      if (M <= 2) {
        Y -= 1;
        M += 12;
      }
      double A = std::floor(Y / 100.0);
      double B = 2 - A + std::floor(A / 4.0);
      double JD_utc = std::floor(365.25 * (Y + 4716)) + std::floor(30.6001 * (M + 1)) + D + B - 1524.5;
      // ΔT (TT - UTC) in seconds for Sep 2025
      double deltaT_sec = 70.9;
      double JD_tt = JD_utc + deltaT_sec / 86400.0;
      // Preparatory variables (degrees) - Meeus Chapter 47
      double T = (JD_tt - 2451545.0) / 36525.0;
      double Lprime = 218.3164477 + 481267.88123421 * T - 0.0015786 * T*T + T*T*T / 538841.0 - T*T*T*T / 65194000.0;
      double D_deg = 297.8501921 + 445267.1114034 * T - 0.0018819 * T*T + T*T*T / 545868.0 - T*T*T*T / 113065000.0;
      double Msun = 357.5291092 + 35999.0502909 * T - 0.0001536 * T*T + T*T*T / 24490000.0;
      double Mprime = 134.9633964 + 477198.8675055 * T + 0.0087414 * T*T + T*T*T / 69699.0 - T*T*T*T / 14712000.0;
      double F_deg = 93.2720950 + 483202.0175233 * T - 0.0036539 * T*T - T*T*T / 3526000.0 + T*T*T*T / 863310000.0;
      double A1 = fmod(119.75 + 131.849 * T, 360.0);
      double A2 = fmod(53.09 + 479264.290 * T, 360.0);
      double E = 1 - 0.002516 * T - 0.0000074 * T*T;
      // Nutation in longitude (Chapter 22)
      double omega = fmod(125.04452 - 1934.136261 * T + 0.0020708 * T*T + T*T*T / 450000.0, 360.0);
      double delta_psi = (-17.20 * sin(deg2rad(omega)) - 1.32 * sin(deg2rad(2 * (Lprime - F_deg))) - 0.23 * sin(deg2rad(2 * Msun)) + 0.21 * sin(deg2rad(2 * omega))) / 3600.0;
      // Table 47.A: Periodic terms for longitude (l) and distance (r) - 60 terms
      struct TermLR { int d, m, mp, f; double l, r; };
      TermLR terms_lr[] = {
        {0,0,1,0,6288774,-20905355}, {2,0,-1,0,1274027,-3699111}, {2,0,0,0,658314,-2955968},
        {0,0,2,0,213618,-569925}, {0,1,0,0,-185116,48888}, {0,0,0,2,-114332,-3149},
        {2,0,-2,0,58793,246158}, {2,-1,-1,0,57066,-152138}, {2,0,1,0,53322,-170733},
        {2,-1,0,0,45758,-204586}, {0,1,-1,0,-40923,-129620}, {1,0,0,0,-34720,108743},
        {0,1,1,0,-30383,104755}, {2,0,0,-2,15327,10321}, {0,0,1,2,-12528,0},
        {0,0,1,-2,10980,79661}, {4,0,-1,0,10675,-34782}, {0,0,3,0,10034,-23210},
        {4,0,-2,0,8548,-21636}, {2,1,-1,0,-7888,24208}, {2,1,0,0,-6766,30824},
        {1,0,-1,0,-5163,-8379}, {1,1,0,0,4987,-16675}, {2,-1,1,0,4036,-12831},
        {2,0,2,0,3994,-10445}, {4,0,0,0,3861,-11650}, {2,0,-3,0,3665,14403},
        {0,1,-2,0,-2689,-7003}, {2,0,-1,2,-2602,0}, {2,-1,-2,0,2390,10056},
        {1,0,1,0,-2348,6322}, {2,-2,0,0,2236,-9884}, {0,1,2,0,-2120,5751},
        {0,2,0,0,-2069,0}, {2,-2,-1,0,2048,-4950}, {2,0,1,-2,-1773,4130},
        {2,0,0,2,-1595,0}, {4,0,-3,0,1215,-3958}, {0,0,2,2,-1110,0},
        {3,0,-1,0,-892,3258}, {2,1,1,0,-810,2616}, {4,0,1,0,759,-1897},
        {0,2,-1,0,-713,-2117}, {2,2,-1,0,-700,2354}, {2,1,-2,0,691,0},
        {2,0,3,0,596,0}, {4,0,-1,-2,549,-1423}, {0,0,4,0,537,-1117},
        {4,-1,-1,0,520,-1571}, {1,0,-2,0,-487,-1739}, {2,1,2,0,-399,0},
        {0,0,2,-2,-381,-4421}, {1,1,1,0,351,0}, {3,0,-2,0,-340,0},
        {4,0,-4,0,330,0}, {2,-1,2,0,327,0}, {4,-1,-2,0,323,-876},
        {0,1,3,0,299,0}, {2,0,-1,-2,294,0}, {2,0,-1,4,0,8752}
      };
      int n_lr = sizeof(terms_lr) / sizeof(TermLR);
      // Compute sigma_l, sigma_r
      double sigma_l = 0.0, sigma_r = 0.0;
      for (int i = 0; i < n_lr; i++) {
        double arg = terms_lr[i].d * D_deg + terms_lr[i].m * Msun + terms_lr[i].mp * Mprime + terms_lr[i].f * F_deg;
        double sin_arg = sin(deg2rad(arg));
        double cos_arg = cos(deg2rad(arg));
        double el = 1.0;
        int abs_m = abs(terms_lr[i].m);
        if (abs_m == 1) el = E;
        else if (abs_m == 2) el = E * E;
        sigma_l += terms_lr[i].l * el * sin_arg;
        sigma_r += terms_lr[i].r * el * cos_arg;
      }
      // Moon geocentric ecliptic longitude (degrees) with empirical correction
      double moon_long = fmod(Lprime + (sigma_l / 1000000.0) + (3958.0 * sin(deg2rad(A1)) / 1000000.0) + 
                        (1962.0 * sin(deg2rad(Lprime - F_deg)) / 1000000.0) + (318.0 * sin(deg2rad(A2)) / 1000000.0) + 
                        delta_psi - 0.7, 360.0); // Empirical -0.7° to match reference
      // Sun ecliptic longitude (Chapter 25, 8 terms)
      double L0 = 280.46646 + 36000.76983 * T + 0.0003032 * T * T;
      double Msun_anom = 357.52911 + 35999.05029 * T - 0.0001537 * T * T;
      double C_sun = (1.914602 - 0.004817 * T - 0.000014 * T * T) * sin(deg2rad(Msun_anom)) +
                    (0.019993 - 0.000101 * T) * sin(deg2rad(2 * Msun_anom)) +
                    0.000289 * sin(deg2rad(3 * Msun_anom)) +
                    0.005693 * sin(deg2rad(2 * (Lprime - F_deg))) +
                    0.002100 * sin(deg2rad(2 * (Lprime - Msun_anom))) +
                    0.000589 * sin(deg2rad(2 * D_deg)) +
                    0.000537 * sin(deg2rad(2 * (Lprime - D_deg))) +
                    0.000471 * sin(deg2rad(Msun_anom + 2 * D_deg));
      double sun_long = fmod(L0 + C_sun + delta_psi, 360.0);
      // Elongation (Moon - Sun longitude)
      double elongation = fmod(moon_long - sun_long + 360.0, 360.0);
      // Moon age in days
      double synodic_month = 29.53058867;
      double moon_age_days = (elongation / 360.0) * synodic_month;
      // Phase index (0-7)
      int phase_index = static_cast<int>(round((moon_age_days / synodic_month) * 8.0)) % 8;
      ESP_LOGI(TAG, "Date UTC: %04d-%02d-%02d %02d:%02d:%02d", year, month, day, hour, minute, second);
      ESP_LOGI(TAG, "JD UTC: %.4f, JD TT: %.4f", JD_utc, JD_tt);
      ESP_LOGI(TAG, "Moon longitude: %.4f, Sun longitude: %.4f", moon_long, sun_long);
      ESP_LOGI(TAG, "Elongation: %.4f deg, Moon age: %.4f days old", elongation, moon_age_days);
      ESP_LOGI(TAG, "Phase index: %d", phase_index);
      return phase_index;
}
