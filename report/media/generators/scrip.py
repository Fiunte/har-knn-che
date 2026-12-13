import matplotlib.pyplot as plt
import numpy as np
import os

# Create media directory if it doesn't exist
os.makedirs('media', exist_ok=True)

# ==========================================
# Data Definitions
# ==========================================
versions = ['V0 (-O2)', 'V1 (-O3)', 'V2 (Arch Safe)', 'V3 (Aggr. Math)']
exec_time = [0.6891, 0.6587, 0.5159, 0.2013]
energy = [24.73, 23.32, 18.02, 8.09]

threads = [1, 2, 4, 8]
throughput = [11638.18, 19982.82, 28250.15, 5121.77]
exec_time_omp = [0.2718, 0.1583, 0.1120, 0.6176]

# ==========================================
# Plot 1: Compiler Flags (Time vs Energy)
# ==========================================
x = np.arange(len(versions))
width = 0.35

fig1, ax1 = plt.subplots(figsize=(9, 5))
bars1 = ax1.bar(x - width/2, exec_time, width, label='Execution Time (s)', color='#1f77b4')
ax1.set_ylabel('Execution Time (seconds)', color='#1f77b4', fontweight='bold')
ax1.tick_params(axis='y', labelcolor='#1f77b4')
ax1.set_xticks(x)
ax1.set_xticklabels(versions, fontweight='bold')

ax2 = ax1.twinx()
bars2 = ax2.bar(x + width/2, energy, width, label='Energy (Joules)', color='#ff7f0e')
ax2.set_ylabel('Energy Consumption (Joules)', color='#ff7f0e', fontweight='bold')
ax2.tick_params(axis='y', labelcolor='#ff7f0e')

for bar in bars1:
    ax1.annotate(f'{bar.get_height():.4f}s', (bar.get_x() + bar.get_width() / 2, bar.get_height()), 
                 ha='center', va='bottom', fontsize=9, xytext=(0, 2), textcoords='offset points')
for bar in bars2:
    ax2.annotate(f'{bar.get_height():.2f}J', (bar.get_x() + bar.get_width() / 2, bar.get_height()), 
                 ha='center', va='bottom', fontsize=9, xytext=(0, 2), textcoords='offset points')

plt.title('Impact of Compiler Optimizations on Time and Energy', pad=15, fontweight='bold')
fig1.tight_layout()
plt.grid(axis='y', linestyle='--', alpha=0.3)
plt.savefig('media/compiler_flags.png', dpi=300, bbox_inches='tight')
plt.close(fig1)

# ==========================================
# Plot 2: OpenMP Thread Scaling 
# ==========================================
fig2, ax3 = plt.subplots(figsize=(8, 5))
color3 = '#2ca02c'
ax3.set_xlabel('Number of OpenMP Threads', fontweight='bold')
ax3.set_ylabel('Throughput (Inferences / s)', color=color3, fontweight='bold')
line1 = ax3.plot(threads, throughput, marker='o', color=color3, linewidth=2, markersize=8, label='Throughput')
ax3.tick_params(axis='y', labelcolor=color3)
ax3.set_xticks(threads)
ax3.grid(True, linestyle='--', alpha=0.5)

# Extend Y limit slightly so the top annotation doesn't get clipped
ax3.set_ylim(0, max(throughput) * 1.15)

peak_idx = throughput.index(max(throughput))
ax3.annotate('Peak Throughput', 
             xy=(threads[peak_idx], throughput[peak_idx]), 
             xytext=(0, 25), textcoords='offset points', # Pushed 25 pixels directly UP
             arrowprops=dict(facecolor='black', shrink=0.05, width=1.5, headwidth=5),
             ha='center', fontweight='bold')

ax4 = ax3.twinx()
color4 = '#d62728'
ax4.set_ylabel('Execution Time (seconds)', color=color4, fontweight='bold')
line2 = ax4.plot(threads, exec_time_omp, marker='s', color=color4, linewidth=2, markersize=8, linestyle='--', label='Execution Time')
ax4.tick_params(axis='y', labelcolor=color4)

# Extend Y limit slightly so the bottom annotation doesn't get clipped
ax4.set_ylim(0, max(exec_time_omp) * 1.1)

# New Arrow: Minimum Time
min_time_idx = exec_time_omp.index(min(exec_time_omp))
ax4.annotate('Minimum Time', 
             xy=(threads[min_time_idx], exec_time_omp[min_time_idx]), 
             xytext=(0, -35), textcoords='offset points', # Pushed 35 pixels directly DOWN
             arrowprops=dict(facecolor='#d62728', shrink=0.05, width=1.5, headwidth=5),
             ha='center', color=color4, fontweight='bold')

plt.title('OpenMP Thread Scaling on i7-7700K', pad=15, fontweight='bold')
fig2.tight_layout()
plt.savefig('media/thread_scaling.png', dpi=300, bbox_inches='tight')
plt.close(fig2)

# ==========================================
# Plot 3: Time / Energy Ratio (Point Graph)
# ==========================================
# Ratio = Execution Time / Energy Consumption (s/J)
ratios = [t / e for t, e in zip(exec_time, energy)]

fig3, ax5 = plt.subplots(figsize=(8, 5))
color5 = '#9467bd'

ax5.plot(versions, ratios, marker='D', color=color5, linewidth=2.5, markersize=9, linestyle='-')
ax5.set_ylabel('Ratio (Seconds / Joule)', color=color5, fontweight='bold')
ax5.set_title('Execution Time to Energy Consumption Ratio', pad=15, fontweight='bold')
ax5.tick_params(axis='y', labelcolor=color5)
ax5.grid(True, linestyle='--', alpha=0.5)

# Annotate points
for i, txt in enumerate(ratios):
    ax5.annotate(f'{txt:.4f}', (x[i], ratios[i]), 
                 textcoords="offset points", xytext=(0, 12), ha='center', fontweight='bold')

# Set limits slightly wider to make room for annotations
y_min, y_max = min(ratios), max(ratios)
ax5.set_ylim(y_min - (y_max - y_min)*0.2, y_max + (y_max - y_min)*0.2)

fig3.tight_layout()
plt.savefig('media/efficiency_ratio.png', dpi=300, bbox_inches='tight')
plt.close(fig3)

print("All plots successfully generated and saved to the 'media' folder.")