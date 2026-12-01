import { BrowserRouter, Routes, Route, Navigate } from 'react-router-dom';
import { ThemeProvider } from './components/ThemeProvider';
import { ToastProvider } from './components/ToastProvider';
import { AppShell } from './components/Navigation';
import { HomePage } from './pages/HomePage';
import { ExperimentsPage } from './pages/ExperimentsPage';
import { NewExperimentPage } from './pages/NewExperimentPage';
import { ExperimentDetailPage } from './pages/ExperimentDetailPage';
import { ProblemsPage, ProblemDetailPage } from './pages/ProblemsPage';
import { CertifierPage } from './pages/CertifierPage';
import { CashMachineLabPage } from './pages/CashMachineLabPage';
import { LabsPage } from './pages/LabsPage';
import { FailureAtlasPage } from './pages/FailureAtlasPage';
import { DocsPage } from './pages/DocsPage';
import { VisualizerPage } from './pages/VisualizerPage';

export function AppRoutes() {
  return (
    <ThemeProvider>
      <ToastProvider>
        <AppShell>
          <Routes>
            <Route path="/" element={<HomePage />} />
            <Route path="/visualizer" element={<VisualizerPage />} />
            <Route path="/experiments" element={<ExperimentsPage />} />
            <Route path="/experiments/new" element={<NewExperimentPage />} />
            <Route path="/experiments/:id" element={<ExperimentDetailPage />} />
            <Route path="/certifier" element={<CertifierPage />} />
            <Route path="/cash-machine" element={<CashMachineLabPage />} />
            <Route path="/labs" element={<LabsPage />} />
            <Route path="/atlas" element={<FailureAtlasPage />} />
            <Route path="/problems" element={<ProblemsPage />} />
            <Route path="/problems/:problemId" element={<ProblemDetailPage />} />
            <Route path="/docs" element={<DocsPage />} />
            <Route path="*" element={<Navigate to="/" replace />} />
          </Routes>
        </AppShell>
      </ToastProvider>
    </ThemeProvider>
  );
}

export default function App() {
  return (
    <BrowserRouter>
      <AppRoutes />
    </BrowserRouter>
  );
}
