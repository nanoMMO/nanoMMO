<?php

namespace App\Http\Controllers;

use Illuminate\Support\Facades\DB;

class ReportController extends Controller
{
    public function index()
    {
        // The newest first, with both characters' names, which a deleted
        // character leaves empty.
        $reports = DB::table('reports')
            ->leftJoin('players as reporting', 'reporting.id', '=', 'reports.reporter')
            ->leftJoin('players as reported', 'reported.id', '=', 'reports.reported')
            ->orderByDesc('reports.id')
            ->limit(100)
            ->get([
                'reports.id',
                'reports.reason',
                'reports.reported_at',
                'reports.handled_at',
                'reporting.name as reporter',
                'reported.name as name',
                'reported.world',
            ]);

        return view('reports', ['reports' => $reports]);
    }

    public function update(string $report)
    {
        DB::table('reports')
            ->where('id', $report)
            ->whereNull('handled_at')
            ->update(['handled_at' => DB::raw('CURRENT_TIMESTAMP')]);

        return redirect('/reports');
    }
}
