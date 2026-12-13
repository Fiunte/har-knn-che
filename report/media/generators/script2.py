import matplotlib.pyplot as plt
import numpy as np
import os

# Create media directory if it doesn't exist
os.makedirs('media', exist_ok=True)

# ==========================================
# Data Definitions
# ==========================================
datasets = ['WISDM\n(43 Features, 6 Classes)', 'PAMAP2\n(90 Features, 22 Classes)']
baseline_tp = [4589.77, 1962.27]
optimized_tp = [28250.15, 8954.96]

x = np.arange(len(datasets))
width = 0.35

# ==========================================
# Generate Plot
# ==========================================
fig, ax = plt.subplots(figsize=(8, 5))

# Plot bars
bars1 = ax.bar(x - width/2, baseline_tp, width, label='Baseline (-O2, Serial)', color='#7f7f7f')
bars2 = ax.bar(x + width/2, optimized_tp, width, label='Optimized (-O3, 4 Threads, SIMD)', color='#1f77b4')

# Formatting
ax.set_ylabel('Throughput (Inferences / second)', fontweight='bold')
ax.set_title('Cross-Dataset Performance Scaling', pad=15, fontweight='bold')
ax.set_xticks(x)
ax.set_xticklabels(datasets, fontweight='bold')
ax.legend()
ax.grid(axis='y', linestyle='--', alpha=0.5)

# Annotate bar values
for bar in bars1:
    ax.annotate(f'{bar.get_height():.0f}', (bar.get_x() + bar.get_width() / 2, bar.get_height()), 
                 ha='center', va='bottom', xytext=(0, 3), textcoords='offset points', fontsize=9)
for bar in bars2:
    ax.annotate(f'{bar.get_height():.0f}', (bar.get_x() + bar.get_width() / 2, bar.get_height()), 
                 ha='center', va='bottom', xytext=(0, 3), textcoords='offset points', fontsize=9)

# Annotate Speedup Ratios
ax.annotate('6.15x Speedup', xy=(x[0] + width/2, optimized_tp[0]), xytext=(0, 15), 
            textcoords='offset points', ha='center', fontweight='bold', color='#2ca02c')
ax.annotate('4.56x Speedup', xy=(x[1] + width/2, optimized_tp[1]), xytext=(0, 15), 
            textcoords='offset points', ha='center', fontweight='bold', color='#2ca02c')

# Extend Y limit slightly so annotations don't clip
ax.set_ylim(0, max(optimized_tp) * 1.2)

fig.tight_layout()
plt.savefig('media/cross_dataset.png', dpi=300, bbox_inches='tight')
plt.close()

print("Cross-Dataset validation plot successfully generated and saved to 'media/cross_dataset.png'.")