<?php

namespace App\Http\Controllers;

use App\Models\Account;
use Illuminate\Database\UniqueConstraintViolationException;
use Illuminate\Http\Request;
use Illuminate\Support\Facades\Auth;

class RegisterController extends Controller
{
    public function create()
    {
        return view('register');
    }

    public function store(Request $request)
    {
        // Same rules as the login server's CheckUsername() and CheckPassword().
        $fields = $request->validate([
            'username' => ['required', 'string', 'between:3,16', 'regex:/^[A-Za-z0-9_]+$/'],
            'password' => ['required', 'string', 'between:8,128', 'confirmed'],
        ], [
            'username.regex' => 'Names are letters, digits and underscores.',
        ], [
            'username' => 'name',
        ]);

        // Rely on the unique key. Checking first would race with a concurrent
        // insert.
        try {
            $account = Account::create([
                'username' => $fields['username'],
                'password_hash' => $fields['password'],
            ]);
        } catch (UniqueConstraintViolationException) {
            return back()
                ->withErrors(['username' => 'That name is taken.'])
                ->onlyInput('username');
        }

        Auth::login($account);
        $request->session()->regenerate();

        return redirect('/');
    }
}
