<x-layout>
    <h1>Reports</h1>
    <table>
        <thead>
            <tr>
                <th>When</th>
                <th>World</th>
                <th>From</th>
                <th>About</th>
                <th>What they did</th>
                <th>Handled</th>
            </tr>
        </thead>
        <tbody>
            @forelse ($reports as $report)
                <tr>
                    <td>{{ $report->reported_at }}</td>
                    <td>{{ $report->world }}</td>
                    <td>{{ $report->reporter }}</td>
                    <td>{{ $report->name }}</td>
                    <td>{{ $report->reason }}</td>
                    <td>
                        @if ($report->handled_at)
                            {{ $report->handled_at }}
                        @else
                            <form method="post" action="/reports/{{ $report->id }}">
                                @csrf
                                <button>Handled</button>
                            </form>
                        @endif
                    </td>
                </tr>
            @empty
                <tr>
                    <td colspan="6">Nobody has reported a player yet.</td>
                </tr>
            @endforelse
        </tbody>
    </table>
</x-layout>
