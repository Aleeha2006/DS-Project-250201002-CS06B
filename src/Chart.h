#pragma once
#include <cmath>
#include "UI.h"
#include "../benchmarks/Benchmark.h"

void drawLineChart(int x1, int y1, int x2, int y2, const string& title, const char* unit,
                   double v[4][4], int lines, const char* names[], int colors[], bool logScale) {
    card(x1, y1, x2, y2, title);
    int lx = x1 + 20;
    for (int l = 0; l < lines; l++) {
        box(lx, y1 + 44, lx + 16, y1 + 58, colors[l], -1);
        text(lx + 24, y1 + 42, names[l], 1, TEXT1, BG2);
        lx += 40 + textW(names[l], 1);
    }
    text(x2 - 20 - textW(logScale ? "log scale: each line = 10x" : "linear scale", 1), y1 + 42,
         logScale ? "log scale: each line = 10x" : "linear scale", 1, TEXT2, BG2);

    double lo = 1e18, hi = 0;
    for (int l = 0; l < lines; l++)
        for (int k = 0; k < 4; k++)
            if (v[l][k] >= 0) {
                double x = logScale ? (v[l][k] < 0.01 ? 0.01 : v[l][k]) : v[l][k];
                if (x < lo)
                    lo = x;
                if (x > hi)
                    hi = x;
            }
    if (hi <= 0)
        return;
    double bottom, top;
    if (logScale) {
        bottom = floor(log10(lo));
        top = ceil(log10(hi));
        if (top == bottom)
            top++;
    } else {
        bottom = 0;
        top = hi * 1.15;
    }

    int left = x1 + 90, right = x2 - 60, base = y2 - 60, roof = y1 + 105;
    setcolor(EDGE);
    if (logScale)
        for (int p = (int)bottom; p <= (int)top; p++) {
            int y = base - (int)((base - roof) * (p - bottom) / (top - bottom));
            line(left, y, right, y);
            char label[20];
            if (p < 0)
                sprintf(label, "%g", pow(10.0, p));
            else
                sprintf(label, "%.0f", pow(10.0, p));
            text(left - 10 - textW(label, 1), y - 9, label, 1, TEXT2, BG2);
        }
    else
        for (int g = 0; g <= 4; g++) {
            int y = base - (base - roof) * g / 4;
            line(left, y, right, y);
            char label[20];
            sprintf(label, "%.1f", top * g / 4);
            text(left - 10 - textW(label, 1), y - 9, label, 1, TEXT2, BG2);
        }
    text(x1 + 20, roof - 30, unit, 1, TEXT2, BG2);

    const char* sizeNames[4] = {"10k", "25k", "50k", "100k"};
    int px[4];
    for (int k = 0; k < 4; k++) {
        px[k] = left + 40 + (right - left - 80) * k / 3;
        textCenter(px[k], base + 12, "N = " + string(sizeNames[k]), 1, TEXT1, BG2);
    }

    int used[4], usedCount = 0;
    for (int l = 0; l < lines; l++) {
        int py[4];
        bool ok = true;
        for (int k = 0; k < 4; k++) {
            if (v[l][k] < 0) {
                ok = false;
                break;
            }
            double f = logScale ? (log10(v[l][k] < 0.01 ? 0.01 : v[l][k]) - bottom) / (top - bottom)
                                : v[l][k] / top;
            py[k] = base - (int)((base - roof) * f);
        }
        if (!ok)
            continue;
        setcolor(colors[l]);
        setlinestyle(SOLID_LINE, 0, THICK_WIDTH);
        for (int k = 0; k < 3; k++)
            line(px[k], py[k], px[k + 1], py[k + 1]);
        setlinestyle(SOLID_LINE, 0, NORM_WIDTH);
        setfillstyle(SOLID_FILL, colors[l]);
        for (int k = 0; k < 4; k++)
            fillellipse(px[k], py[k], 5, 5);
        char label[30];
        sprintf(label, v[l][3] < 10 ? "%.2f" : "%.0f", v[l][3]);
        int ly = py[3] - 9;
        for (int u = 0; u < usedCount; u++)
            if (ly > used[u] - 16 && ly < used[u] + 16) {
                ly = used[u] + 16;
                u = -1;
            }
        used[usedCount++] = ly;
        text(px[3] + 10, ly, label, 1, colors[l], BG2);
    }
}
