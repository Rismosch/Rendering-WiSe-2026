import numpy as np
import matplotlib
import matplotlib.pyplot as plt
from pathlib import Path

# Create output directory
PLOT_DIR = Path("plots")
PLOT_DIR.mkdir(exist_ok=True)

# PDF
def p_a(x):
    return np.where((x >= -1) & (x <= 1), 3/8 * (x + 1)**2, 0.0)
    
def p_b(x):
    return np.where((x >= -1) & (x <= 1), 3/8 * (x - 1)**2, 0.0)

# quantile function
def q_a(xi):
    return 2 * np.cbrt(xi) - 1

def q_b(xi):
    return 2 * np.cbrt(xi - 1) + 1

# integrals
f_f = lambda x: 1
f_g = lambda x: 3/2 * x**2
f_h = lambda x: np.sin(x)

# random values
xi_a = np.array([0.1, 0.3, 0.5, 0.7, 0.9])
xi_b = np.array([0.0, 0.2, 0.4, 0.6, 0.8])

# plot p_a
print("generate plots...")

x = np.linspace(-1, 1, 500)

plt.figure(figsize=(8, 5))
plt.plot(x, p_a(x), label=r"$p_a(x)$")
plt.xlabel("x")
plt.ylabel(r"$p_a(x)$")
plt.title("Monte Carlo integration")
plt.grid(True)
plt.legend()
plt.tight_layout()
plt.savefig(PLOT_DIR / "pdf_pa.png", dpi=300)
plt.close()

# plot q_a
xi = np.linspace(0, 1, 500)

plt.figure(figsize=(8, 5))
plt.plot(xi, q_a(xi), label=r"$F_a^{-1}(\xi)$")
plt.xlabel(r"$\xi$")
plt.ylabel("x")
plt.title("Quantile function (inverse CDF)")
plt.grid(True)
plt.legend()
plt.tight_layout()
plt.savefig(PLOT_DIR / "quantile_pa.png", dpi=300)
plt.close()

# plot p_b
x = np.linspace(-1, 1, 500)

plt.figure(figsize=(8, 5))
plt.plot(x, p_b(x), label=r"$p_b(x)$")
plt.xlabel("x")
plt.ylabel(r"$p_b(x)$")
plt.title("Monte Carlo integration")
plt.grid(True)
plt.legend()
plt.tight_layout()
plt.savefig(PLOT_DIR / "pdf_pb.png", dpi=300)
plt.close()

# plot q_a
xi = np.linspace(0, 1, 500)

plt.figure(figsize=(8, 5))
plt.plot(xi, q_b(xi), label=r"$F_b^{-1}(\xi)$")
plt.xlabel(r"$\xi$")
plt.ylabel("x")
plt.title("Quantile function (inverse CDF)")
plt.grid(True)
plt.legend()
plt.tight_layout()
plt.savefig(PLOT_DIR / "quantile_pb.png", dpi=300)
plt.close()

print(f"plots saved to: {PLOT_DIR.resolve()}")

# compute integrals
def compute_integral(samples, f, pdf):
    N = len(samples)
    sum = 0
    
    for x in samples:
        sum += f(x) / pdf(x)
        
    return sum / N

print()
print("ii)")
I_f_a = compute_integral(q_a(xi_a), f_f, p_a)
I_g_a = compute_integral(q_a(xi_a), f_g, p_a)
I_h_a = compute_integral(q_a(xi_a), f_h, p_a)
print(f"I_f = {I_f_a}")
print(f"I_g = {I_g_a}")
print(f"I_h = {I_h_a}")

print()
print("iii)")
I_f_b = compute_integral(q_b(xi_b), f_f, p_b)
I_g_b = compute_integral(q_b(xi_b), f_g, p_b)
I_h_b = compute_integral(q_b(xi_b), f_h, p_b)
print(f"I_f = {I_f_b}")
print(f"I_g = {I_g_b}")
print(f"I_h = {I_h_b}")

print()
print("iv)")
print(f"I_f = {(I_f_a+I_f_b)/2}")
print(f"I_g = {(I_g_a+I_g_b)/2}")
print(f"I_h = {(I_h_a+I_h_b)/2}")

# multi-sample importance sampling
def compute_integral_mi(f):
    N_a = len(xi_a)
    N_b = len(xi_b)
    sum = 0
    
    for x in q_a(xi_a):
        d = N_a * p_a(x) + N_b * p_b(x)
        sum += f(x) / d
    
    for x in q_b(xi_b):
        d = N_a * p_a(x) + N_b * p_b(x)
        sum += f(x) / d
    
    return sum

print()
print("v)")
I_f_mi = compute_integral_mi(f_f)
I_g_mi = compute_integral_mi(f_g)
I_h_mi = compute_integral_mi(f_h)
print(f"I_f = {I_f_mi}")
print(f"I_g = {I_g_mi}")
print(f"I_h = {I_h_mi}")

# done!
print()
print(f"done!")