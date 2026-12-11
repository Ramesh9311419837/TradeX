
"use client";

import { useState } from "react";
import type { FormEvent } from "react";
import Link from "next/link";
import { useRouter } from "next/navigation";

export default function RegisterPage() {
  const router = useRouter();

  const [name, setName] = useState("");
  const [email, setEmail] = useState("");
  const [password, setPassword] = useState("");
  const [confirmPassword, setConfirmPassword] = useState("");

  const [loading, setLoading] = useState(false);
  const [error, setError] = useState("");
  const [success, setSuccess] = useState("");

  async function handleSubmit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault();

    setError("");
    setSuccess("");

    if (password !== confirmPassword) {
      setError("The passwords do not match.");
      return;
    }

    if (password.length < 8) {
      setError("Password must contain at least 8 characters.");
      return;
    }

    setLoading(true);

    try {
      const response = await fetch("/api/tradex/auth/register", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        cache: "no-store",
        body: JSON.stringify({
          name: name.trim(),
          email: email.trim(),
          password,
        }),
      });

      const data = await response.json();

      if (!response.ok || !data.success) {
        throw new Error(
          data.error || data.message || "Registration failed."
        );
      }

      setSuccess(
        `Account created successfully${
          data.userId ? ` (Account #${data.userId})` : ""
        }. You can now sign in.`
      );

      setName("");
      setEmail("");
      setPassword("");
      setConfirmPassword("");
    } catch (err) {
      setError(
        err instanceof Error
          ? err.message
          : "Could not create account."
      );
    } finally {
      setLoading(false);
    }
  }

  return (
    <main style={styles.page}>
      <div style={styles.glow} />

      <section style={styles.card}>
        <Link href="/register" style={styles.brand}>
          <span style={styles.brandIcon}>T</span>

          <span>
            <strong style={styles.brandName}>TradeX</strong>
            <small style={styles.brandCaption}>
              SIMULATED EXCHANGE
            </small>
          </span>
        </Link>

        <div style={styles.headingBlock}>
          <span style={styles.eyebrow}>GET STARTED</span>

          <h1 style={styles.heading}>Create your account</h1>

          <p style={styles.subtitle}>
            Set up your account to explore simulated stock trading.
          </p>
        </div>

        {error && (
          <div role="alert" style={styles.error}>
            {error}
          </div>
        )}

        {success && (
          <div role="status" style={styles.success}>
            {success}
            {" "}
            <Link href="/login" style={styles.link}>
              Go to login
            </Link>
          </div>
        )}

        <form onSubmit={handleSubmit} style={styles.form}>
          <label style={styles.label}>
            Full name

            <input
              style={styles.input}
              type="text"
              autoComplete="name"
              placeholder="Your name"
              value={name}
              onChange={(event) => setName(event.target.value)}
              maxLength={100}
              required
            />
          </label>

          <label style={styles.label}>
            Email address

            <input
              style={styles.input}
              type="email"
              autoComplete="email"
              placeholder="you@example.com"
              value={email}
              onChange={(event) => setEmail(event.target.value)}
              maxLength={254}
              required
            />
          </label>

          <label style={styles.label}>
            Password

            <input
              style={styles.input}
              type="password"
              autoComplete="new-password"
              placeholder="At least 8 characters"
              value={password}
              onChange={(event) => setPassword(event.target.value)}
              minLength={8}
              required
            />
          </label>

          <label style={styles.label}>
            Confirm password

            <input
              style={styles.input}
              type="password"
              autoComplete="new-password"
              placeholder="Enter password again"
              value={confirmPassword}
              onChange={(event) =>
                setConfirmPassword(event.target.value)
              }
              minLength={8}
              required
            />
          </label>

          <button
            style={styles.button}
            type="submit"
            disabled={loading}
          >
            {loading ? "Creating account..." : "Create account"}
          </button>
        </form>

        <p style={styles.switchText}>
          Already have an account?{" "}
          <Link href="/login" style={styles.link}>
            Sign in
          </Link>
        </p>

        <p style={styles.disclaimer}>
          Paper trading only. No real money or securities are involved.
        </p>
      </section>
    </main>
  );
}

const styles = {
  page: {
    minHeight: "100vh",
    display: "grid",
    placeItems: "center",
    padding: "32px 18px",
    position: "relative" as const,
    overflow: "hidden",
    background: "#080f1d",
    color: "#e8eef8",
    fontFamily: "Arial, Helvetica, sans-serif",
  },
  glow: {
    position: "absolute" as const,
    width: 520,
    height: 520,
    borderRadius: "50%",
    background: "rgba(35, 105, 190, 0.16)",
    filter: "blur(100px)",
    top: "8%",
    right: "12%",
    pointerEvents: "none" as const,
  },
  card: {
    position: "relative" as const,
    width: "100%",
    maxWidth: 470,
    boxSizing: "border-box" as const,
    padding: "36px",
    border: "1px solid #25354d",
    borderRadius: 20,
    background: "rgba(15, 27, 45, 0.96)",
    boxShadow: "0 24px 80px rgba(0,0,0,0.35)",
  },
  brand: {
    display: "inline-flex",
    alignItems: "center",
    gap: 12,
    textDecoration: "none",
    color: "inherit",
  },
  brandIcon: {
    display: "grid",
    placeItems: "center",
    width: 42,
    height: 42,
    borderRadius: 12,
    background: "#2563eb",
    color: "white",
    fontSize: 23,
    fontWeight: 800,
  },
  brandName: {
    display: "block",
    fontSize: 20,
    letterSpacing: "0.02em",
  },
  brandCaption: {
    display: "block",
    marginTop: 3,
    color: "#8ca0bb",
    fontSize: 9,
    letterSpacing: "0.14em",
  },
  headingBlock: {
    marginTop: 34,
    marginBottom: 22,
  },
  eyebrow: {
    color: "#62a4ff",
    fontSize: 11,
    fontWeight: 700,
    letterSpacing: "0.15em",
  },
  heading: {
    margin: "10px 0 8px",
    fontSize: 29,
    lineHeight: 1.2,
  },
  subtitle: {
    margin: 0,
    color: "#9aabc1",
    fontSize: 14,
    lineHeight: 1.6,
  },
  form: {
    display: "grid",
    gap: 15,
  },
  label: {
    display: "grid",
    gap: 7,
    color: "#dce6f4",
    fontSize: 13,
    fontWeight: 600,
  },
  input: {
    width: "100%",
    boxSizing: "border-box" as const,
    border: "1px solid #344760",
    borderRadius: 10,
    padding: "12px 14px",
    background: "#0b1728",
    color: "#f4f7fb",
    outline: "none",
    fontSize: 14,
  },
  button: {
    marginTop: 5,
    border: 0,
    borderRadius: 10,
    padding: "14px 16px",
    background: "#2563eb",
    color: "white",
    fontWeight: 700,
    fontSize: 15,
    cursor: "pointer",
  },
  error: {
    marginBottom: 16,
    padding: "11px 13px",
    border: "1px solid #783b43",
    borderRadius: 9,
    background: "#351c25",
    color: "#ffb9bd",
    fontSize: 13,
  },
  success: {
    marginBottom: 16,
    padding: "11px 13px",
    border: "1px solid #286447",
    borderRadius: 9,
    background: "#143326",
    color: "#a9ebc9",
    fontSize: 13,
    lineHeight: 1.5,
  },
  switchText: {
    margin: "22px 0 0",
    textAlign: "center" as const,
    color: "#9aabc1",
    fontSize: 13,
  },
  link: {
    color: "#75adff",
    fontWeight: 700,
    textDecoration: "none",
  },
  disclaimer: {
    margin: "25px 0 0",
    paddingTop: 17,
    borderTop: "1px solid #27364b",
    color: "#71849e",
    fontSize: 11,
    lineHeight: 1.5,
    textAlign: "center" as const,
  },
};
