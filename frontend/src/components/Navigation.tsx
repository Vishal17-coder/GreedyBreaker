import { useState } from 'react';
import { Link, useLocation } from 'react-router-dom';
import type { ReactNode } from 'react';
import { ThemeToggle } from './ThemeProvider';

interface NavLinkItem {
  to: string;
  label: string;
  short: string;
  matchPrefix?: boolean;
}

const PRIMARY_NAV: NavLinkItem[] = [
  { to: '/', label: 'Overview', short: 'OV' },
  { to: '/visualizer', label: 'Pipeline Visualizer', short: 'VZ', matchPrefix: true },
  { to: '/experiments', label: 'Experiments', short: 'EX', matchPrefix: true },
  { to: '/experiments/new', label: 'New Experiment', short: 'NW' },
  { to: '/certifier', label: 'Certifier', short: 'CT', matchPrefix: true },
  { to: '/cash-machine', label: 'Cash Machine Lab', short: 'CM', matchPrefix: true },
  { to: '/labs', label: 'Ratio & Complexity Lab', short: 'LB', matchPrefix: true },
  { to: '/atlas', label: 'Failure Atlas', short: 'AT', matchPrefix: true },
  { to: '/problems', label: 'Problems', short: 'PB', matchPrefix: true },
  { to: '/docs', label: 'Documentation', short: 'DC', matchPrefix: true },
];

export function Navigation({
  mobileOpen,
  onCloseMobile,
}: {
  mobileOpen?: boolean;
  onCloseMobile?: () => void;
}) {
  const loc = useLocation();

  const isActive = (item: NavLinkItem) => {
    if (item.to === '/') return loc.pathname === '/';
    if (item.to === '/experiments/new') return loc.pathname === '/experiments/new';
    if (item.to === '/experiments') {
      return loc.pathname === '/experiments' || (loc.pathname.startsWith('/experiments/') && loc.pathname !== '/experiments/new');
    }
    return item.matchPrefix ? loc.pathname.startsWith(item.to) : loc.pathname === item.to;
  };

  return (
    <aside
      id="workbench-sidebar"
      className={`wb-sidebar${mobileOpen ? ' open' : ''}`}
      aria-label="Workbench sidebar navigation"
    >
      <div className="wb-sidebar-brand">
        <Link to="/" className="nav-brand" onClick={onCloseMobile} aria-label="Greedy Breaker home">
          <span className="nav-brand-icon" aria-hidden="true">GB</span>
          <span>
            <strong>Greedy Breaker</strong>
            <span className="wb-brand-sub">Research Workbench</span>
          </span>
        </Link>
      </div>

      <nav className="wb-sidebar-nav" aria-label="Main navigation">
        <div className="wb-nav-section-title">Workbench</div>
        <div className="wb-nav-list" role="list">
          {PRIMARY_NAV.map(item => {
            const active = isActive(item);
            return (
              <Link
                key={item.to}
                to={item.to}
                role="listitem"
                aria-current={active ? 'page' : undefined}
                className={`wb-nav-link${active ? ' active' : ''}`}
                onClick={onCloseMobile}
              >
                <span className="wb-nav-code mono" aria-hidden="true">{item.short}</span>
                <span>{item.label}</span>
              </Link>
            );
          })}
        </div>
      </nav>

      <div className="wb-sidebar-footer">
        <Link
          to="/experiments/new"
          className="btn btn-primary"
          style={{ width: '100%' }}
          id="nav-new-experiment"
          onClick={onCloseMobile}
        >
          + New Experiment
        </Link>
        <div className="wb-engine-pill">
          <span className="wb-dot" aria-hidden="true" />
          <span>C++20 Exact Oracles</span>
        </div>
      </div>
    </aside>
  );
}

export function AppShell({ children }: { children: ReactNode }) {
  const [mobileOpen, setMobileOpen] = useState(false);

  return (
    <div className="wb-shell">
      <a href="#main-content" className="skip-link">
        Skip to main content
      </a>

      <Navigation mobileOpen={mobileOpen} onCloseMobile={() => setMobileOpen(false)} />

      {mobileOpen && (
        <button
          type="button"
          className="wb-backdrop"
          aria-label="Close navigation menu"
          onClick={() => setMobileOpen(false)}
        />
      )}

      <div className="wb-main-col">
        <header className="wb-topbar">
          <div className="wb-topbar-left">
            <button
              type="button"
              className="btn btn-secondary btn-sm wb-menu-btn"
              aria-label="Toggle navigation menu"
              aria-expanded={mobileOpen}
              aria-controls="workbench-sidebar"
              onClick={() => setMobileOpen(o => !o)}
            >
              ☰ Menu
            </button>
            <Link to="/" className="wb-topbar-title">
              Greedy Breaker Workbench
            </Link>
          </div>
          <div className="wb-topbar-right">
            <ThemeToggle />
            <Link to="/experiments/new" className="btn btn-primary btn-sm">
              + Run Search
            </Link>
          </div>
        </header>

        <div className="wb-content">{children}</div>
      </div>
    </div>
  );
}
