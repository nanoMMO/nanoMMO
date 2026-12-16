<?php

namespace App\Http\Controllers;

use Illuminate\Http\Request;
use Illuminate\Support\Facades\DB;
use Illuminate\Validation\Rule;

class ShopController extends Controller
{
    public function index()
    {
        $characters = DB::table('players')
            ->where('account_id', auth()->id())
            ->orderBy('name')
            ->get(['id', 'name', 'world', 'gold']);

        $deliveries = DB::table('deliveries')
            ->join('players', 'players.id', '=', 'deliveries.player')
            ->where('players.account_id', auth()->id())
            ->orderByDesc('deliveries.id')
            ->limit(10)
            ->get([
                'deliveries.item',
                'deliveries.price',
                'deliveries.created_at',
                'deliveries.delivered_at',
                'deliveries.refused_at',
                'players.name',
            ]);

        return view('shop', [
            'items' => config('shop'),
            'characters' => $characters,
            'deliveries' => $deliveries,
        ]);
    }

    public function store(Request $request)
    {
        $request->validate([
            'character' => ['required', 'integer'],
            'item' => ['required', Rule::in(array_keys(config('shop')))],
        ]);
        $item = $request->integer('item');
        $price = config('shop')[$item]['price'];

        return DB::transaction(function () use ($request, $item, $price) {
            $character = DB::table('players')
                ->where('id', $request->integer('character'))
                ->where('account_id', auth()->id())
                ->lockForUpdate()
                ->sole();
            $waiting = DB::table('deliveries')
                ->where('player', $character->id)
                ->whereNull('delivered_at')
                ->whereNull('refused_at')
                ->sum('price');

            if (($character->gold ?? 0) - $waiting < $price) {
                return back()
                    ->withErrors(['item' => "{$character->name} hasn't the gold for that, with what's waiting to be delivered."])
                    ->onlyInput('character');
            }

            DB::table('deliveries')->insert([
                'player' => $character->id,
                'item' => $item,
                'price' => $price,
            ]);

            return back()->onlyInput('character');
        });
    }
}
